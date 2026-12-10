/* Bounded streaming ALZ2 container. CRC is checked before a decoded block
 * reaches the parser. Earlier records are ignored if any later check fails. */
#include "alf_packed.h"
#include "alf_adf.h"
#include "alf_profile.h"
#ifdef ALF_LZ4_68000
extern void alf_packed_copy_68000(const uint8_t *, uint8_t *, uint32_t);
extern uint32_t alf_packed_crc32_68000(const uint8_t *, uint32_t);
#endif
static uint32_t be16(const uint8_t *p) { return ((uint32_t)p[0] << 8) | p[1]; }
static uint32_t be32(const uint8_t *p) { return (be16(p) << 16) | be16(p+2); }
/* Validate only the bounded source header. Its host-generated ID is a
 * freshness label, not a claim that the source payload has been rehashed. */
int alf_packed_identify(const uint8_t *p, size_t length, uint8_t id[ALF_CATALOG_ID_BYTES])
{
    if (length < ALF_PACK_HEADER || p[0]!='A' || p[1]!='L' || p[2]!='Z' || p[3]!='2') return -1;
    uint32_t total = be32(p+4), blocks = be16(p+10);
    if (!total || total > ALF_CATALOG_BYTES || be16(p+8) != ALF_PACK_BLOCK
        || blocks != (total+ALF_PACK_BLOCK-1)/ALF_PACK_BLOCK
        || alf_adf_crc(p,60) != be32(p+60)) return -1;
    unsigned int nonzero = 0;
    for (unsigned int i=12; i<44; i++) nonzero |= p[i];
    if (!nonzero) return -1;
    for (unsigned int i=44; i<60; i++) if (p[i]) return -1;
    if (id) for (unsigned int i=0; i<ALF_CATALOG_ID_BYTES; i++) id[i]=p[12+i];
    return 0;
}
void alf_packed_begin(struct alf_packed_stream *stream, struct alf_catalog_parser *parser)
{
    stream->parser = parser;
    stream->total = stream->produced = stream->blocks = stream->decoded = 0;
    stream->state = stream->used = stream->raw = stream->packed = stream->failed = 0;
}
static int decode_block(struct alf_packed_stream *s)
{
#ifdef ALF_PROFILE_ENABLED
    unsigned int parent = alf_profile_enter(ALF_P_UNPACK);
#endif
    int invalid = alf_lz4_decode(s->input, s->packed, s->output, s->raw);
#ifdef ALF_PROFILE_ENABLED
    alf_profile_leave(parent);
    parent = alf_profile_enter(ALF_P_BLOCK_CRC);
#endif
#ifdef ALF_LZ4_68000
    uint32_t crc = invalid ? 0 : alf_packed_crc32_68000(s->output, s->raw);
#else
    uint32_t crc = invalid ? 0 : alf_adf_crc(s->output, s->raw);
#endif
#ifdef ALF_PROFILE_ENABLED
    alf_profile_leave(parent);
#endif
    if (invalid || crc != s->crc) return -1;
#ifdef ALF_PROFILE_ENABLED
    parent = alf_profile_enter(ALF_P_PARSE);
    alf_metrics.count[ALF_C_BYTES] += s->raw;
    alf_metrics.count[ALF_C_BLOCKS]++;
#endif
    invalid = alf_catalog_feed(s->parser, s->output, s->raw);
#ifdef ALF_PROFILE_ENABLED
    alf_profile_leave(parent);
#endif
    return invalid;
}
int alf_packed_feed(void *context, const uint8_t *bytes, size_t length)
{
    struct alf_packed_stream *s = context;
    if (s->failed) return -1;
    while (length) {
        if (s->state == 3) goto invalid;
        unsigned int need = s->state == 0 ? ALF_PACK_HEADER : s->state == 1 ? 8 : s->packed;
        size_t take = need - s->used;
        if (take > length) take = length;
        uint8_t *out = s->state == 2 ? s->input : s->header;
        unsigned int used = s->used;
#ifdef ALF_LZ4_68000
        alf_packed_copy_68000(bytes, out + used, (uint32_t)take);
#else
        uint8_t *destination = out + used;
        for (size_t i = 0; i < take; i++) destination[i] = bytes[i];
#endif
        s->used = used + take; bytes += take; length -= take;
        if (s->used != need) continue;
        s->used = 0;
        if (s->state == 0) {
            if (alf_packed_identify(s->header, ALF_PACK_HEADER, 0)) goto invalid;
            s->total = be32(s->header+4); s->blocks = be16(s->header+10);
            if (!s->total || s->total > ALF_CATALOG_BYTES || be16(s->header+8) != ALF_PACK_BLOCK
                || s->blocks != (s->total+ALF_PACK_BLOCK-1)/ALF_PACK_BLOCK) goto invalid;
            s->state = 1;
        } else if (s->state == 1) {
            s->raw = be16(s->header); s->packed = be16(s->header+2); s->crc = be32(s->header+4);
            uint32_t expected = s->total - s->produced;
            if (expected > ALF_PACK_BLOCK) expected = ALF_PACK_BLOCK;
            if (!expected || s->raw != expected || !s->packed || s->packed > ALF_PACK_INPUT) goto invalid;
            s->state = 2;
        } else {
            if (decode_block(s)) goto invalid;
            s->produced += s->raw; s->decoded++;
            s->state = s->decoded == s->blocks ? 3 : 1;
        }
    }
    return 0;
invalid:
    s->failed = 1;
    return -1;
}
int alf_packed_finish(const struct alf_packed_stream *s)
{
    return s->failed || s->state != 3 || s->used || s->produced != s->total
        || s->decoded != s->blocks ? -1 : 0;
}
