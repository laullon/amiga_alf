/* Persistent prepared records, with a cheap ID match on normal boots.
 * Only 512-byte descriptors have CRCs. The body is verified byte-for-byte when
 * SAVED, and bounds-checked when LOADED. A printable body change can go unnoticed
 * on a hit: that is the explicitly chosen speed/rebuild policy, not CRC proof.
 * All writes target an inactive bank; a verified commit descriptor is last.
 */
#include "alf_catalog_cache.h"
#include "alf_cache_checks.h"
#include "alf_profile.h"
#include "alf_packed.h"
#include <stddef.h>
#if ALF_CACHE_BLOCK != ALF_PACK_BLOCK
#error Cache and LZ4 codec block bounds must agree
#endif

#define COMMITTED UINT32_C(0x434d4954)
static const uint8_t magic[8] = {'A','L','F','C','A','C','H','3'};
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

/* ALFCACH3 directory lengths live inside the checked 512-byte descriptor.
 * Each independent block starts on a sector boundary. Equal raw/packed length
 * means a literal block; shorter payloads are LZ4. No body CRC runs on hits. */
static uint32_t sector_bytes(uint32_t n) { return (n+511u)&~UINT32_C(511); }
static void header_encode(uint8_t h[512],unsigned int slot,uint32_t count,
    uint32_t generation,const uint8_t id[32],uint32_t codec,uint32_t stored,
    const uint16_t lengths[ALF_CACHE_BLOCKS])
{
    zero(h,512);copy(h,magic,8);put32(h+8,3);put32(h+12,ALF_CACHE_RECORD_BYTES);
    put32(h+16,count);put32(h+20,count*ALF_CACHE_RECORD_BYTES);copy(h+24,id,32);
    put32(h+56,generation);put32(h+60,COMMITTED);put32(h+64,slot);
    put32(h+68,codec);put32(h+72,stored);
    uint32_t blocks=codec?(count*ALF_CACHE_RECORD_BYTES+ALF_CACHE_BLOCK-1u)/ALF_CACHE_BLOCK:0;
    put32(h+76,blocks);
    for(unsigned int i=0;i<blocks;i++) { h[80+i*2]=(uint8_t)(lengths[i]>>8);h[81+i*2]=(uint8_t)lengths[i]; }
    put32(h+508,alf_cache_crc32(h,508));
}
void alf_cache_header_encode(uint8_t h[512],unsigned int slot,uint32_t count,
    uint32_t generation,const uint8_t id[32])
{ header_encode(h,slot,count,generation,id,ALF_CACHE_RAW,sector_bytes(count*ALF_CACHE_RECORD_BYTES),0); }
int alf_cache_header_decode(const uint8_t h[512],unsigned int slot,struct alf_cache_descriptor *d)
{
    d->valid=0;d->slot=slot;
    if(slot>1||!equal(h,magic,8)||be32(h+8)!=3||be32(h+12)!=ALF_CACHE_RECORD_BYTES
        ||be32(h+16)>ALF_CACHE_MAX_GAMES||be32(h+20)!=be32(h+16)*ALF_CACHE_RECORD_BYTES
        ||!be32(h+56)||be32(h+60)!=COMMITTED||be32(h+64)!=slot
        ||!valid_id(h+24)||be32(h+508)!=alf_cache_crc32(h,508))return -1;
    d->count=be32(h+16);d->bytes=be32(h+20);d->generation=be32(h+56);
    d->codec=be32(h+68);d->stored_bytes=be32(h+72);d->blocks=be32(h+76);
    uint32_t total=0,remaining=d->bytes;
    if(d->codec==ALF_CACHE_RAW) {
        if(d->blocks||d->stored_bytes!=sector_bytes(d->bytes))return -1;
    } else if(d->codec==ALF_CACHE_LZ4) {
        if(!remaining||d->blocks!=(remaining+ALF_CACHE_BLOCK-1u)/ALF_CACHE_BLOCK
            ||d->blocks>ALF_CACHE_BLOCKS||d->stored_bytes>=sector_bytes(d->bytes))return -1;
    } else return -1;
    for(unsigned int i=0;i<ALF_CACHE_BLOCKS;i++) {
        unsigned int n=((unsigned int)h[80+i*2]<<8)|h[81+i*2];d->block_bytes[i]=(uint16_t)n;
        if(i<d->blocks) {
            uint32_t raw=remaining>ALF_CACHE_BLOCK?ALF_CACHE_BLOCK:remaining;
            if(!n||n>raw)return -1;
            total+=sector_bytes(n);remaining-=raw;
        } else if(n)return -1;
    }
    if(d->codec&&total!=d->stored_bytes)return -1;
    for(unsigned int i=80+ALF_CACHE_BLOCKS*2;i<508;i++)if(h[i])return -1;
    copy(d->id,h+24,32);d->valid=1;return 0;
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
static int load_raw(const struct alf_cache_io *io,const struct alf_cache_descriptor *d,
                     struct alf_catalog_game *games)
{
    uint8_t block[512];uint32_t base=alf_cache_data_offset(d->slot);
#ifdef __m68k__
    uint32_t full=d->bytes&~UINT32_C(511),tail=d->bytes-full;
    /* Match cache_disk's existing 22-sector transfer batches, publishing only
     * between completed requests. Raw fallback keeps the same disk I/O shape. */
    for(uint32_t at=0;at<full;) {
        uint32_t take=full-at;if(take>22u*512u)take=22u*512u;
        if(io->read(io->context,base+at,((uint8_t *)games)+at,take))return -1;
        at+=take;
        if(io->progress)io->progress(io->context,at/ALF_CACHE_RECORD_BYTES,d->count);
    }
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
    return 0;
}
static int load_compressed(const struct alf_cache_io *io,const struct alf_cache_descriptor *d,
    struct alf_catalog_game *games)
{
#ifdef __m68k__
    const size_t workspace_bytes=ALF_CACHE_BLOCK;
#else
    const size_t workspace_bytes=ALF_CACHE_BLOCK*2u;
#endif
    if(!io->allocate||!io->release)return -1;
    uint8_t *work=io->allocate(workspace_bytes);
    if(!work)return -1;
    uint32_t offset=alf_cache_data_offset(d->slot),produced=0;
#ifndef __m68k__
    uint8_t record[74];size_t used=0,entries=0;
#endif
    int error=0;
    for(unsigned int i=0;i<d->blocks;i++) {
        uint32_t raw=d->bytes-produced;if(raw>ALF_CACHE_BLOCK)raw=ALF_CACHE_BLOCK;
        uint32_t length=d->block_bytes[i],padded=sector_bytes(length);
        if(io->read(io->context,offset,work,padded)) { error=-1;break; }
#ifdef __m68k__
        uint8_t *output=((uint8_t *)games)+produced;
#else
        uint8_t *output=work+ALF_CACHE_BLOCK;
#endif
        uint32_t start=io->clock?io->clock():0;
#ifdef ALF_PROFILE_ENABLED
        unsigned int parent=alf_profile_enter(ALF_P_UNPACK);
#endif
        if(length==raw)copy(output,work,raw);
        else error=alf_lz4_decode(work,length,output,raw);
#ifdef ALF_PROFILE_ENABLED
        alf_profile_leave(parent);
#endif
        if(io->clock&&io->unpack_ticks)*io->unpack_ticks+=io->clock()-start;
        if(error)break;
#ifndef __m68k__
        for(uint32_t n=0;n<raw;n++) {
            record[used++]=output[n];
            if(used==74) { decode_record(&games[entries++],record);used=0; }
        }
#endif
        produced+=raw;offset+=padded;
        if(io->progress)io->progress(io->context,produced/ALF_CACHE_RECORD_BYTES,d->count);
    }
    io->release(work,workspace_bytes);
    return error||produced!=d->bytes?-1:0;
}
int alf_cache_load(const struct alf_cache_io *io,const struct alf_cache_descriptor *d,
    struct alf_catalog_game *games,size_t capacity)
{
    if(!d||!d->valid||d->slot>1||d->count>capacity||d->count>ALF_CACHE_MAX_GAMES
        ||d->bytes!=d->count*ALF_CACHE_RECORD_BYTES||!io||!io->read
        ||d->stored_bytes>ALF_CACHE_MAX_GAMES*ALF_CACHE_RECORD_BYTES
        ||(io->clear&&io->clear(io->context)))return -1;
    if(d->codec==ALF_CACHE_RAW) {
        if(d->blocks||d->stored_bytes!=sector_bytes(d->bytes))return -1;
    } else if(d->codec==ALF_CACHE_LZ4) {
        if(!d->bytes||d->blocks>ALF_CACHE_BLOCKS
            ||d->blocks!=(d->bytes+ALF_CACHE_BLOCK-1u)/ALF_CACHE_BLOCK
            ||d->stored_bytes>=sector_bytes(d->bytes))return -1;
        uint32_t remaining=d->bytes,total=0;
        for(unsigned int i=0;i<d->blocks;i++) {
            uint32_t raw=remaining>ALF_CACHE_BLOCK?ALF_CACHE_BLOCK:remaining,n=d->block_bytes[i];
            if(!n||n>raw)return -1;
            remaining-=raw;total+=sector_bytes(n);
        }
        if(total!=d->stored_bytes)return -1;
    } else return -1;
    if(io->stage)io->stage(io->context,ALF_CACHE_LOADING);
    if(io->progress)io->progress(io->context,0,d->count);
    int error=d->codec==ALF_CACHE_RAW?load_raw(io,d,games):
        d->codec==ALF_CACHE_LZ4?load_compressed(io,d,games):-1;
    if(error)return -1;
    if(io->progress)io->progress(io->context,d->count,d->count);
    /* Keep bounded-field/scalar checks, without a whole-body checksum. */
    uint32_t start=io->clock?io->clock():0;
#ifdef ALF_PROFILE_ENABLED
    unsigned int parent=alf_profile_enter(ALF_P_PARSE);
#endif
    int result=alf_cache_valid_prefix(games,d->count)==d->count?0:-1;
#ifdef ALF_PROFILE_ENABLED
    alf_profile_leave(parent);
#endif
    if(io->clock&&io->validation_ticks)*io->validation_ticks+=io->clock()-start;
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
/* A save borrows about 40 KiB only while encoding. Source-stream scratch has
 * already been released. No large automatic array enters the KS1.3 stack. */
#define SAVE_WORK (ALF_CACHE_BLOCK+ALF_PACK_INPUT+4096u*2u)
static unsigned int encode_block(uint8_t *work,const struct alf_catalog_game *games,
    size_t count,uint32_t position)
{
    uint32_t raw=(uint32_t)count*74u-position;if(raw>ALF_CACHE_BLOCK)raw=ALF_CACHE_BLOCK;
    for(uint32_t p=0;p<raw;p+=512)body_sector(work+p,games,count,position+p);
    uint8_t *packed=work+ALF_CACHE_BLOCK;
    uint16_t *table=(uint16_t *)(void *)(packed+ALF_PACK_INPUT);
    int n=alf_cache_lz4_encode(work,raw,packed,ALF_PACK_INPUT,table);
    if(n<=0||(uint32_t)n>=raw) { copy(packed,work,raw);return (unsigned int)raw; }
    return (unsigned int)n;
}
static int store_prepared(const struct alf_cache_io *io,const struct alf_cache_descriptor slots[2],
    const uint8_t id[32],struct alf_catalog_game *games,size_t count,uint32_t *verified)
{
    uint8_t expected[512],actual[512];uint16_t lengths[ALF_CACHE_BLOCKS];int active=-1,error=-1;
    uint32_t codec=ALF_CACHE_RAW,stored=padded_bytes(count),blocks=0;
    uint8_t *work=0;*verified=0;
    if(!io||!io->read||!io->write||!io->sync)return -1;
    if(count&&io->allocate&&io->release)work=io->allocate(SAVE_WORK);
    if(work) {
        uint32_t total=0;blocks=((uint32_t)count*74u+ALF_CACHE_BLOCK-1u)/ALF_CACHE_BLOCK;
        for(uint32_t i=0;i<blocks;i++) {
            lengths[i]=(uint16_t)encode_block(work,games,count,i*ALF_CACHE_BLOCK);
            total+=sector_bytes(lengths[i]);
        }
        if(total<stored) { codec=ALF_CACHE_LZ4;stored=total; }
    }
    for(unsigned int i=0;i<2;i++)if(slots[i].valid
        &&(active<0||newer(slots[i].generation,slots[active].generation)))active=(int)i;
    unsigned int slot=active<0?0u:(unsigned int)(1-active);
    uint32_t generation=active<0?1u:slots[active].generation+1u;if(!generation)generation=1;
    uint32_t header=alf_cache_descriptor_offset(slot),base=alf_cache_data_offset(slot);
    if(io->stage)io->stage(io->context,ALF_CACHE_SAVING);
    zero(expected,512);
    if(io->write(io->context,header,expected,512)||io->sync(io->context)
        ||io->read(io->context,header,actual,512)||!equal(expected,actual,512))goto done;
    /* Regenerate deterministic blocks for writing and byte verification. The
     * descriptor is published only after the entire stored body is checked. */
    for(unsigned int pass=0;pass<2;pass++) {
        uint32_t position=0;
        if(codec==ALF_CACHE_RAW) {
            for(uint32_t p=0;p<stored;p+=512) {
                body_sector(expected,games,count,p);
                if(!pass) { if(io->write(io->context,base+p,expected,512))goto done; }
                else { if(io->read(io->context,base+p,actual,512)||!equal(expected,actual,512))goto done;*verified+=512; }
            }
        } else for(uint32_t i=0;i<blocks;i++) {
            unsigned int n=encode_block(work,games,count,i*ALF_CACHE_BLOCK);
            if(n!=lengths[i])goto done;
            uint8_t *encoded=work+ALF_CACHE_BLOCK;uint32_t padded=sector_bytes(n);
            zero(encoded+n,padded-n);
            if(!pass) { if(io->write(io->context,base+position,encoded,padded))goto done; }
            else for(uint32_t p=0;p<padded;p+=512) {
                if(io->read(io->context,base+position+p,actual,512)||!equal(encoded+p,actual,512))goto done;
                *verified+=512;
            }
            position+=padded;
        }
        if(!pass&&io->sync(io->context))goto done;
    }
    header_encode(expected,slot,(uint32_t)count,generation,id,codec,stored,lengths);
    if(io->write(io->context,header,expected,512)||io->sync(io->context)
        ||io->read(io->context,header,actual,512)||!equal(expected,actual,512))goto done;
    error=0;
done:
    if(work)io->release(work,SAVE_WORK);
    return error;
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
    report->slot=UINT32_MAX;report->generation=0;report->codec=report->stored_bytes=0;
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
            report->codec=slots[slot].codec;report->stored_bytes=slots[slot].stored_bytes;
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
