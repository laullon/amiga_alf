/* Persistent prepared records, with a cheap ID match on normal boots.
 * Only 512-byte descriptors have CRCs. The body is verified byte-for-byte when
 * SAVED, and bounds-checked when LOADED. A printable body change can go unnoticed
 * on a hit: that is the explicitly chosen speed/rebuild policy, not CRC proof.
 * All writes target an inactive bank; a verified commit descriptor is last.
 */
#include "alf_catalog_cache.h"
#include "alf_cache_checks.h"
#include "alf_profile.h"
#include <stddef.h>

#define COMMITTED UINT32_C(0x434d4954)
static const uint8_t magic[8] = {'A','L','F','C','A','C','H','2'};
static void copy(uint8_t *to, const uint8_t *from, size_t n) { while (n--) *to++=*from++; }
static void zero(uint8_t *to, size_t n) { while (n--) *to++=0; }
static int equal(const uint8_t *a, const uint8_t *b, size_t n)
{ while (n--) if (*a++ != *b++) return 0; return 1; }
static uint32_t be32(const uint8_t *p)
{ return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3]; }
static void put32(uint8_t *p, uint32_t n)
{ p[0]=(uint8_t)(n>>24);p[1]=(uint8_t)(n>>16);p[2]=(uint8_t)(n>>8);p[3]=(uint8_t)n; }
static int valid_id(const uint8_t id[ALF_CACHE_ID_BYTES])
{ unsigned int bits=0;for (unsigned int i=0;i<ALF_CACHE_ID_BYTES;i++) bits|=id[i];return bits!=0; }
static int newer(uint32_t a, uint32_t b)
{ return a != b && (uint32_t)(a-b) < UINT32_C(0x80000000); }
uint32_t alf_cache_descriptor_offset(unsigned int slot)
{ return slot ? ALF_CACHE_DESCRIPTOR1 : ALF_CACHE_DESCRIPTOR0; }
uint32_t alf_cache_data_offset(unsigned int slot)
{ return ALF_CACHE_DATA0 + slot * ALF_CACHE_STRIDE; }

void alf_cache_header_encode(uint8_t header[512], unsigned int slot, uint32_t count,
                             uint32_t generation, const uint8_t id[ALF_CACHE_ID_BYTES])
{
    zero(header,512); copy(header,magic,8);
    put32(header+8,2); put32(header+12,ALF_CACHE_RECORD_BYTES);
    put32(header+16,count); put32(header+20,count*ALF_CACHE_RECORD_BYTES);
    copy(header+24,id,ALF_CACHE_ID_BYTES); put32(header+56,generation);
    put32(header+60,COMMITTED); put32(header+64,slot);
    put32(header+508,alf_cache_crc32(header,508));
}
int alf_cache_header_decode(const uint8_t header[512], unsigned int slot,
                             struct alf_cache_descriptor *out)
{
    out->valid=0; out->slot=slot;
    if (slot>1 || !equal(header,magic,8) || be32(header+8)!=2
        || be32(header+12)!=ALF_CACHE_RECORD_BYTES || be32(header+16)>ALF_CACHE_MAX_GAMES
        || be32(header+20)!=be32(header+16)*ALF_CACHE_RECORD_BYTES
        || !be32(header+56) || be32(header+60)!=COMMITTED || be32(header+64)!=slot
        || be32(header+508)!=alf_cache_crc32(header,508)) return -1;
    for (unsigned int i=68;i<508;i++) if (header[i]) return -1;
    unsigned int nonzero=0;
    for (unsigned int i=24;i<56;i++) nonzero|=header[i];
    if (!nonzero) return -1;
    out->count=be32(header+16);out->bytes=be32(header+20);out->generation=be32(header+56);
    copy(out->id,header+24,ALF_CACHE_ID_BYTES);out->valid=1;
    return 0;
}
int alf_cache_scan(const struct alf_cache_io *io, struct alf_cache_descriptor slots[2])
{
    uint8_t header[512];unsigned int errors=0;
    for (unsigned int slot=0;slot<2;slot++) { slots[slot].valid=0;slots[slot].slot=slot; }
    if (!io || !io->read || (io->clear && io->clear(io->context))) return -1;
    for (unsigned int slot=0;slot<2;slot++) {
        if (io->read(io->context,alf_cache_descriptor_offset(slot),header,512)) errors++;
        else (void)alf_cache_header_decode(header,slot,&slots[slot]);
    }
    return errors==2 ? -1 : 0;
}
int alf_cache_match(const struct alf_cache_descriptor slots[2], const uint8_t id[ALF_CACHE_ID_BYTES])
{
    int match=-1;
    if (!slots) return -1;
    for (unsigned int i=0;i<2;i++) if (slots[i].valid && equal(slots[i].id,id,ALF_CACHE_ID_BYTES)) {
        if (match<0 || newer(slots[i].generation,slots[match].generation)) match=(int)i;
    }
    return match;
}

/* The on-disk layout is explicit. Only the known big-endian 68000 ABI may
 * bulk-copy it. Host checks exercise the portable codec instead of dumping
 * native structures (host alignment/endianness can differ). */
#ifdef __m68k__
typedef char cache_size[sizeof(struct alf_catalog_game)==ALF_CACHE_RECORD_BYTES?1:-1];
typedef char cache_folder[offsetof(struct alf_catalog_game,folder)==24?1:-1];
typedef char cache_image[offsetof(struct alf_catalog_game,image)==33?1:-1];
typedef char cache_disk_count[offsetof(struct alf_catalog_game,disks)==56?1:-1];
typedef char cache_year[offsetof(struct alf_catalog_game,year)==67?1:-1];
typedef char cache_category[offsetof(struct alf_catalog_game,category)==72?1:-1];
typedef char cache_crc[offsetof(struct alf_catalog_game,crc)==46?1:-1];
typedef char cache_sample[offsetof(struct alf_catalog_game,sample_sector)==54?1:-1];
typedef char cache_genre[offsetof(struct alf_catalog_game,genre)==57?1:-1];
typedef char cache_fav[offsetof(struct alf_catalog_game,favourite)==73?1:-1];
#else
static void encode_record(uint8_t p[74], const struct alf_catalog_game *g)
{
    copy(p,(const uint8_t *)g->title,24);copy(p+24,(const uint8_t *)g->folder,9);
    copy(p+33,(const uint8_t *)g->image,13);put32(p+46,g->crc);put32(p+50,g->sample_crc);
    p[54]=(uint8_t)(g->sample_sector>>8);p[55]=(uint8_t)g->sample_sector;p[56]=g->disks;
    copy(p+57,(const uint8_t *)g->genre,10);copy(p+67,(const uint8_t *)g->year,5);
    p[72]=g->category;p[73]=g->favourite;
}
static void decode_record(struct alf_catalog_game *g, const uint8_t p[74])
{
    copy((uint8_t *)g->title,p,24);copy((uint8_t *)g->folder,p+24,9);
    copy((uint8_t *)g->image,p+33,13);g->crc=be32(p+46);g->sample_crc=be32(p+50);
    g->sample_sector=(uint16_t)(((uint16_t)p[54]<<8)|p[55]);g->disks=p[56];
    copy((uint8_t *)g->genre,p+57,10);copy((uint8_t *)g->year,p+67,5);
    g->category=p[72];g->favourite=p[73];
}
#endif
static uint32_t padded_bytes(size_t count)
{ return ((uint32_t)count*ALF_CACHE_RECORD_BYTES+511u)&~UINT32_C(511); }
static void body_sector(uint8_t block[512], const struct alf_catalog_game *games,
                         size_t count, uint32_t position)
{
    uint32_t length=(uint32_t)count*ALF_CACHE_RECORD_BYTES;
    zero(block,512);
#ifdef __m68k__
    size_t take=length-position;if (take>512) take=512;
    copy(block,((const uint8_t *)games)+position,take);
#else
    uint8_t record[74];size_t used=0;
    while (used<512 && position<length) {
        unsigned int offset=position%74u;
        size_t take=74u-offset;if (take>512-used) take=512-used;
        encode_record(record,&games[position/74u]);copy(block+used,record+offset,take);
        used+=take;position+=(uint32_t)take;
    }
#endif
}
int alf_cache_load(const struct alf_cache_io *io, const struct alf_cache_descriptor *d,
                     struct alf_catalog_game *games, size_t capacity)
{
    uint8_t block[512];
    if (!d || !d->valid || d->slot>1 || d->count>capacity || d->count>ALF_CACHE_MAX_GAMES
        || d->bytes!=d->count*ALF_CACHE_RECORD_BYTES || !io || !io->read
        || (io->clear && io->clear(io->context))) return -1;
    if (io->stage) io->stage(io->context,ALF_CACHE_LOADING);
    uint32_t base=alf_cache_data_offset(d->slot);
#ifdef __m68k__
    uint32_t full=d->bytes&~UINT32_C(511),tail=d->bytes-full;
    if (full && io->read(io->context,base,games,full)) return -1;
    if (tail) {
        if (io->read(io->context,base+full,block,512)) return -1;
        copy(((uint8_t *)games)+full,block,tail);
    }
#else
    uint8_t record[74];size_t used=0,count=0;
    for (uint32_t position=0;position<padded_bytes(d->count);position+=512) {
        if (io->read(io->context,base+position,block,512)) return -1;
        size_t take=d->bytes-position;if (take>512) take=512;
        for (size_t i=0;i<take;i++) {
            record[used++]=block[i];
            if (used==74) { decode_record(&games[count++],record);used=0; }
        }
    }
#endif
    /* No whole-body checksum here. Sane printable corruption is deliberately
     * accepted; ID/version/bounds plus a force-rebuild path are the policy. */
    uint32_t start=io->clock?io->clock():0;
#ifdef ALF_PROFILE_ENABLED
    unsigned int parent=alf_profile_enter(ALF_P_PARSE);
#endif
    int result=alf_cache_valid_prefix(games,d->count)==d->count ? 0 : -1;
#ifdef ALF_PROFILE_ENABLED
    alf_profile_leave(parent);
#endif
    if (io->clock && io->validation_ticks) *io->validation_ticks+=io->clock()-start;
    return result;
}
static int normalize_field(char *text, size_t length)
{
    size_t i=0;while (i<length && text[i]) i++;
    if (i==length) return -1;
    while (i<length) text[i++]=0;
    return 0;
}
static int prepare(struct alf_catalog_game *games, size_t count)
{
    for (size_t i=0;i<count;i++) {
        struct alf_catalog_game *g=&games[i];
        if (normalize_field(g->title,24)||normalize_field(g->folder,9)
            ||normalize_field(g->image,13)||normalize_field(g->genre,10)
            ||normalize_field(g->year,5)) return -1;
    }
    return alf_cache_valid_prefix(games,count)==count ? 0 : -1;
}
static int store_prepared(const struct alf_cache_io *io, const struct alf_cache_descriptor slots[2],
    const uint8_t id[ALF_CACHE_ID_BYTES], struct alf_catalog_game *games, size_t count,
    uint32_t *verified)
{
    uint8_t expected[512],actual[512];int active=-1;
    *verified=0;
    if (!io || !io->read || !io->write || !io->sync) return -1;
    for (unsigned int i=0;i<2;i++) if (slots[i].valid
        && (active<0 || newer(slots[i].generation,slots[active].generation))) active=(int)i;
    unsigned int slot=active<0?0u:(unsigned int)(1-active);
    uint32_t generation=active<0?1u:slots[active].generation+1u;
    if (!generation) generation=1;
    uint32_t header=alf_cache_descriptor_offset(slot),base=alf_cache_data_offset(slot);
    if (io->stage) io->stage(io->context,ALF_CACHE_SAVING);
    /* Invalidate the inactive descriptor before touching its old body. Read
     * it back after sync so a dropped invalidation cannot preserve a stale ID. */
    zero(expected,512);
    if (io->write(io->context,header,expected,512)||io->sync(io->context)
        ||io->read(io->context,header,actual,512)||!equal(expected,actual,512)) return -1;
    for (uint32_t p=0;p<padded_bytes(count);p+=512) {
        body_sector(expected,games,count,p);
        if (io->write(io->context,base+p,expected,512)) return -1;
    }
    if (io->sync(io->context)) return -1;
    for (uint32_t p=0;p<padded_bytes(count);p+=512) {
        body_sector(expected,games,count,p);
        if (io->read(io->context,base+p,actual,512)||!equal(expected,actual,512)) return -1;
        *verified+=512;
    }
    /* Full byte comparison, stronger than a CRC, happens only when saving.
     * Publishing the checked descriptor is the final flushed device operation. */
    alf_cache_header_encode(expected,slot,(uint32_t)count,generation,id);
    if (io->write(io->context,header,expected,512)||io->sync(io->context)
        ||io->read(io->context,header,actual,512)||!equal(expected,actual,512)) return -1;
    return 0;
}
int alf_cache_store(const struct alf_cache_io *io, const struct alf_cache_descriptor slots[2],
    const uint8_t id[ALF_CACHE_ID_BYTES], struct alf_catalog_game *games, size_t count,
    size_t capacity, uint32_t *verified)
{
    *verified=0;
    if (count>capacity || count>ALF_CACHE_MAX_GAMES || !valid_id(id) || prepare(games,count)) return -1;
    return store_prepared(io,slots,id,games,count,verified);
}
enum alf_catalog_read_result alf_cache_library(const struct alf_cache_io *io,
    alf_cache_source source, void *source_context, struct alf_catalog_game *games,
    size_t capacity, int force, struct alf_cache_report *report)
{
    struct alf_cache_descriptor slots[2];size_t count=0;int slot=-1;
    report->outcome=ALF_CACHE_NONE;report->count=report->source_calls=0;
    report->rebuilt_bad_cache=report->verified_bytes=0;
    report->slot=UINT32_MAX;report->generation=0;
    zero(report->id,ALF_CACHE_ID_BYTES);
    (void)alf_cache_scan(io,slots);
    report->source_calls++;
    enum alf_catalog_read_result result=source(source_context,force?0:slots,games,capacity,
                                               &count,report->id,&slot);
    if (result==ALF_CATALOG_CACHED) {
        if (slot>=0 && slot<2 && alf_cache_match(slots,report->id)==slot
            && !alf_cache_load(io,&slots[slot],games,capacity)) {
            report->outcome=ALF_CACHE_HIT;report->count=slots[slot].count;
            report->slot=(uint32_t)slot;report->generation=slots[slot].generation;
            return ALF_CATALOG_READ;
        }
        /* One bounded retry: a broken cache must never recurse or expose
         * partial records. A NULL candidate list forces source validation. */
        report->rebuilt_bad_cache=1;report->source_calls++;
        result=source(source_context,0,games,capacity,&count,report->id,&slot);
    }
    if (result!=ALF_CATALOG_READ) return result==ALF_CATALOG_CACHED?ALF_CATALOG_INVALID:result;
    if (count>capacity || count>ALF_CACHE_MAX_GAMES || !valid_id(report->id) || prepare(games,count)) return ALF_CATALOG_INVALID;
    report->count=(uint32_t)count;
    report->outcome=store_prepared(io,slots,report->id,games,count,&report->verified_bytes)
        ?ALF_CACHE_UNSAVED:ALF_CACHE_CREATED;
    return ALF_CATALOG_READ;
}
