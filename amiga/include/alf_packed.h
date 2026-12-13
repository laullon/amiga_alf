#ifndef ALF_PACKED_H
#define ALF_PACKED_H
#include "alf_catalog.h"
#define ALF_PACK_HEADER 64u
#define ALF_CATALOG_ID_BYTES 32u
#define ALF_PACK_BLOCK 16384u
#define ALF_PACK_INPUT (ALF_PACK_BLOCK + ALF_PACK_BLOCK / 255u + 16u)
#define ALF_PACK_FILE_BYTES (64ul + 32ul * (8ul + ALF_PACK_INPUT))
/* ALZ2: fixed 64-byte BE header, SHA-256 source ID computed on the desktop,
 * small header CRC, then unchanged independent raw-LZ4 blocks. Source IDs are
 * compared on cache hits; the Amiga never hashes the full source just to check
 * freshness. One allocation, no full expanded text or history allocation. */
struct alf_packed_stream {
    struct alf_catalog_parser *parser;
    uint32_t total, produced, blocks, decoded, crc;
    unsigned int state, used, raw, packed, failed;
    uint8_t header[ALF_PACK_HEADER], input[ALF_PACK_INPUT], output[ALF_PACK_BLOCK];
};
int alf_packed_identify(const uint8_t *, size_t, uint8_t id[ALF_CATALOG_ID_BYTES]);
void alf_packed_begin(struct alf_packed_stream *, struct alf_catalog_parser *);
int alf_packed_feed(void *, const uint8_t *, size_t);
int alf_packed_finish(const struct alf_packed_stream *);
/* Separate input/output buffers. Bounds checked; output undefined on error.
 * Empty raw LZ4 is accepted by the codec, but container blocks are nonempty. */
/* Cache saves use a caller-owned 8 KiB table; no hidden allocation/state. */
int alf_cache_lz4_encode(const uint8_t *, size_t, uint8_t *, size_t, uint16_t[4096]);
int alf_lz4_decode(const uint8_t *, uint32_t, uint8_t *, uint32_t);
#endif
