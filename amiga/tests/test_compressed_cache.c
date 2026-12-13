/* Exercise the actual compressed writer/loader, journal failures and recovery.
 * Memory callbacks enforce physical bounds; sanitizers check codec workspaces. */
#include "alf_catalog_cache.h"
#include "alf_cache_checks.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct disk { uint8_t bytes[901120];unsigned int writes,fail; };
static unsigned int denied,allocations,progress_calls;
static size_t progress_last;
static void progress(void *context,size_t complete,size_t total)
{
    assert(context && total==4096 && complete<=total);
    if(!complete) { progress_last=0;progress_calls=0; }
    assert(complete>=progress_last);progress_last=complete;progress_calls++;
}
static void *allocate(size_t n) { if(denied)return 0;assert(n<=41472);void *p=malloc(n);if(p)allocations++;return p; }
static void release(void *p,size_t n) { (void)n;assert(p&&allocations);allocations--;free(p); }
static int read_mem(void *ctx,uint32_t at,void *out,size_t n)
{ assert(!(at&511)&&!(n&511)&&at<=901120&&n<=901120-at);memcpy(out,((struct disk *)ctx)->bytes+at,n);return 0; }
static int write_mem(void *ctx,uint32_t at,const void *in,size_t n)
{
    struct disk *d=ctx;int allowed=0;
    for(unsigned int slot=0;slot<2;slot++) {
        uint32_t base=alf_cache_data_offset(slot);
        if((at==alf_cache_descriptor_offset(slot)&&n==512)||(at>=base&&at-base<=303104&&n<=303104-(at-base)))allowed=1;
    }
    assert(allowed&&!(at&511)&&!(n&511));d->writes++;
    if(d->writes==d->fail) { memcpy(d->bytes+at,in,n/2);return -1; }
    memcpy(d->bytes+at,in,n);return 0;
}
static int sync_mem(void *ctx) { (void)ctx;return 0; }
struct source { struct alf_catalog_game *games;uint8_t id[32]; };
static enum alf_catalog_read_result source(void *ctx,const struct alf_cache_descriptor *slots,
    struct alf_catalog_game *games,size_t capacity,size_t *count,uint8_t id[32],int *slot)
{
    struct source *s=ctx;memcpy(id,s->id,32);*slot=alf_cache_match(slots,id);
    if(*slot>=0)return ALF_CATALOG_CACHED;
    assert(capacity>=4096);memcpy(games,s->games,4096*sizeof(*games));*count=4096;return ALF_CATALOG_READ;
}
int main(void)
{
    struct disk *disk=calloc(1,sizeof(*disk));assert(disk);
    struct alf_catalog_game *games=calloc(4096,sizeof(*games)),*loaded=calloc(4096,sizeof(*loaded));assert(games&&loaded);
    for(unsigned int i=0;i<4096;i++) {
        snprintf(games[i].title,24,"Cache game %u",i);snprintf(games[i].folder,9,"G%07u",i);
        strcpy(games[i].image,"D01.ADF");strcpy(games[i].genre,i%2?"RACING":"ACTION");strcpy(games[i].year,"1991");
        games[i].crc=i*7919;games[i].sample_crc=i*104729;games[i].sample_sector=22+i%1738;games[i].disks=1;games[i].category=i%2?2:1;
    }
    struct alf_cache_io io={0};io.context=disk;io.read=read_mem;io.write=write_mem;io.sync=sync_mem;io.clear=sync_mem;io.allocate=allocate;io.release=release;io.progress=progress;
    uint8_t id[32]={1};uint32_t verified;struct alf_cache_descriptor slots[2];
    assert(!alf_cache_scan(&io,slots));
    assert(!alf_cache_store(&io,slots,id,games,4096,4096,&verified));assert(!allocations);
    unsigned int save_calls=disk->writes;assert(save_calls>2&&save_calls<=21);
    assert(!alf_cache_scan(&io,slots));int active=alf_cache_match(slots,id);assert(active>=0);
    assert(slots[active].codec==ALF_CACHE_LZ4&&slots[active].stored_bytes==verified&&verified<303104);
    assert(!alf_cache_load(&io,&slots[active],loaded,4096)&&!allocations);
    assert(progress_last==4096 && progress_calls>=slots[active].blocks+1);
    for(unsigned int i=0;i<4096;i++) {
        assert(!strcmp(games[i].title,loaded[i].title)&&!strcmp(games[i].folder,loaded[i].folder));
        assert(games[i].crc==loaded[i].crc&&games[i].sample_crc==loaded[i].sample_crc&&games[i].sample_sector==loaded[i].sample_sector);
    }
    uint8_t *saved=malloc(901120);assert(saved);memcpy(saved,disk->bytes,901120);
    for(unsigned int fail=1;fail<=save_calls;fail++) {
        memcpy(disk->bytes,saved,901120);disk->writes=0;disk->fail=fail;
        assert(alf_cache_store(&io,slots,id,games,4096,4096,&verified)<0&&!allocations);
        struct alf_cache_descriptor now[2];assert(!alf_cache_scan(&io,now));assert(alf_cache_match(now,id)==active);
        assert(!memcmp(saved+alf_cache_data_offset((unsigned int)active),disk->bytes+alf_cache_data_offset((unsigned int)active),303104));
        assert(!memcmp(saved+alf_cache_descriptor_offset((unsigned int)active),disk->bytes+alf_cache_descriptor_offset((unsigned int)active),512));
    }
    memcpy(disk->bytes,saved,901120);disk->fail=disk->writes=0;
    struct alf_cache_descriptor forged=slots[active];forged.blocks=20;
    assert(alf_cache_load(&io,&forged,loaded,4096)<0&&!allocations);
    forged=slots[active];forged.block_bytes[0]=0;assert(alf_cache_load(&io,&forged,loaded,4096)<0&&!allocations);
    assert(alf_cache_load(&io,&slots[active],loaded,4095)<0);
    /* Compressed input cannot allocate: one checked source retry stores raw. */
    denied=1;struct source src={games,{1}};struct alf_cache_report report;
    assert(alf_cache_library(&io,source,&src,loaded,4096,0,&report)==ALF_CATALOG_READ);
    assert(report.rebuilt_bad_cache&&report.source_calls==2&&report.outcome==ALF_CACHE_CREATED&&!allocations);
    assert(!alf_cache_scan(&io,slots));int latest=alf_cache_match(slots,id);assert(latest>=0&&slots[latest].codec==ALF_CACHE_RAW);
    assert(!alf_cache_load(&io,&slots[latest],loaded,4096));denied=0;
    /* A valid legacy ALFCACH2 descriptor is ignored; source refresh writes v3.
     * Its independent preference area is outside this metadata migration. */
    uint8_t *legacy=disk->bytes+alf_cache_descriptor_offset((unsigned int)latest);
    legacy[7]='2';legacy[11]=2;memset(legacy+68,0,440);
    uint32_t crc=alf_cache_crc32(legacy,508);
    for(unsigned int i=0;i<4;i++)legacy[508+i]=(uint8_t)(crc>>(24-i*8));
    memset(disk->bytes+alf_cache_descriptor_offset((unsigned int)(1-latest)),0,512);
    assert(alf_cache_library(&io,source,&src,loaded,4096,0,&report)==ALF_CATALOG_READ);
    assert(report.source_calls==1&&report.outcome==ALF_CACHE_CREATED&&!allocations);
    /* Invalid LZ4 offset: reject the partial body and rebuild via the source. */
    memcpy(disk->bytes,saved,901120);assert(!alf_cache_scan(&io,slots));active=alf_cache_match(slots,id);
    assert(slots[active].block_bytes[0]<16384);
    memset(disk->bytes+alf_cache_data_offset((unsigned int)active),0,3);
    assert(alf_cache_library(&io,source,&src,loaded,4096,0,&report)==ALF_CATALOG_READ);
    assert(report.rebuilt_bad_cache&&report.source_calls==2&&report.outcome==ALF_CACHE_CREATED&&!allocations);
    assert(!memcmp(saved,disk->bytes,ALF_CACHE_DESCRIPTOR0));
    free(saved);free(games);free(loaded);free(disk);
    puts("Verified compressed cache, all interrupted writes, bounded decode, allocation fallback and source recovery");return 0;
}
