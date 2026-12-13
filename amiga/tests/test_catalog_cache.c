/* Portable journal/policy tests; a memory image simulates sector writes and
 * interrupted updates. The real KS1.3 adapter has a separate emulator test. */
#include "alf_catalog_cache.h"
#include "alf_cache_checks.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

struct memory_disk { uint8_t *bytes; unsigned int writes,fail_write,readonly,drop; };
struct source { uint8_t id[32]; size_t count;unsigned int full,headers,invalid; };
static int mem_read(void *context,uint32_t offset,void *out,size_t n)
{
    struct memory_disk *m=context;
    assert(!(offset&511u)&&!(n&511u));assert(offset<=901120 && n<=901120-offset);
    memcpy(out,m->bytes+offset,n);return 0;
}
static int mem_write(void *context,uint32_t offset,const void *in,size_t n)
{
    struct memory_disk *m=context;int allowed=0;
    for (unsigned int slot=0;slot<2;slot++) {
        uint32_t header=alf_cache_descriptor_offset(slot),base=alf_cache_data_offset(slot);
        if ((offset==header&&n==512)||(offset>=base&&offset-base<=303104&&n<=303104-(offset-base))) allowed=1;
    }
    assert(allowed && !(offset&511u)&&!(n&511u));m->writes++;
    if (m->readonly) return -1;
    if (m->fail_write==m->writes) { memcpy(m->bytes+offset,in,n/2);return -1; }
    if (!m->drop) memcpy(m->bytes+offset,in,n);
    return 0;
}
static int sync_mem(void *context) { (void)context;return 0; }
static enum alf_catalog_read_result source(void *context,const struct alf_cache_descriptor *slots,
    struct alf_catalog_game *games,size_t capacity,size_t *count,uint8_t id[32],int *slot)
{
    struct source *s=context;s->headers++;memcpy(id,s->id,32);
    if (s->invalid) return ALF_CATALOG_INVALID;
    *slot=alf_cache_match(slots,id);
    if (*slot>=0) return ALF_CATALOG_CACHED;
    s->full++;if (s->count>capacity) return ALF_CATALOG_INVALID;
    for (size_t i=0;i<s->count;i++) {
        struct alf_catalog_game *g=&games[i];
        /* Match the real parser: bytes after each NUL may be uninitialized. */
        memset(g,0xa5,sizeof(*g));
        strcpy(g->title,"Game");strcpy(g->folder,"GAME");strcpy(g->image,"D01.ADF");
        strcpy(g->genre,"ACTION");strcpy(g->year,"1991");
        g->crc=0x12345678;g->sample_crc=0xabcdef01;g->sample_sector=22;
        g->disks=1;g->category=1;g->favourite=0;
    }
    *count=s->count;return ALF_CATALOG_READ;
}
static enum alf_catalog_read_result load(struct alf_cache_io *io,struct source *s,
    struct alf_catalog_game *games,int force,struct alf_cache_report *report)
{ return alf_cache_library(io,source,s,games,4096,force,report); }
int main(void)
{
    struct memory_disk disk={calloc(1,901120),0,0,0,0};assert(disk.bytes);
    struct alf_cache_io io={&disk,mem_read,mem_write,sync_mem,sync_mem,0,0,0,0,0,0,0};
    struct source src={{1},3,0,0,0};struct alf_cache_report report;
    struct alf_catalog_game *games=malloc(4096*sizeof(*games));assert(games);
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ);
    assert(report.outcome==ALF_CACHE_CREATED&&report.count==3&&report.verified_bytes==512&&src.full==1);
    unsigned int writes=disk.writes;
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ);
    assert(report.outcome==ALF_CACHE_HIT&&src.full==1&&disk.writes==writes);
    assert(games[0].crc==0x12345678&&games[0].sample_crc==0xabcdef01);
    /* The chosen policy intentionally accepts sane corruption with unchanged
     * IDs. This would FAIL under the old whole-body CRC policy. */
    disk.bytes[ALF_CACHE_DATA0]='X';
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ);
    assert(report.outcome==ALF_CACHE_HIT&&games[0].title[0]=='X'&&src.full==1);
    assert(load(&io,&src,games,1,&report)==ALF_CATALOG_READ);
    assert(report.outcome==ALF_CACHE_CREATED&&src.full==2&&games[0].title[0]=='G');
    /* A required NUL/padding violation triggers one full rebuild, not a loop. */
    struct alf_cache_descriptor slots[2];assert(!alf_cache_scan(&io,slots));
    int active=alf_cache_match(slots,src.id);assert(active==1);
    disk.bytes[alf_cache_data_offset((unsigned int)active)+45]='X';
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ);
    assert(report.rebuilt_bad_cache==1&&report.source_calls==2&&src.full==3);
    src.id[0]=2;
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ);
    assert(report.outcome==ALF_CACHE_CREATED&&src.full==4);
    src.invalid=1;writes=disk.writes;
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_INVALID&&disk.writes==writes);
    src.invalid=0;
    /* Every write interruption in a small save preserves the old committed bank. */
    uint8_t *saved=malloc(901120);assert(saved);memcpy(saved,disk.bytes,901120);
    assert(!alf_cache_scan(&io,slots));int old=alf_cache_match(slots,src.id);assert(old>=0);
    for (unsigned int failure=1;failure<=3;failure++) {
        memcpy(disk.bytes,saved,901120);disk.writes=0;disk.fail_write=failure;src.id[0]=3;
        assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ);
        assert(report.outcome==ALF_CACHE_UNSAVED);
        assert(!memcmp(disk.bytes+alf_cache_descriptor_offset((unsigned int)old),
                       saved+alf_cache_descriptor_offset((unsigned int)old),512));
        disk.fail_write=0;assert(!alf_cache_scan(&io,slots));
        uint8_t old_id[32]={2};assert(alf_cache_match(slots,old_id)==old);
    }
    /* Dropped invalidation cannot leave a valid old header over a new body. */
    memcpy(disk.bytes,saved,901120);disk.drop=1;src.id[0]=2;
    assert(load(&io,&src,games,1,&report)==ALF_CATALOG_READ&&report.outcome==ALF_CACHE_UNSAVED);
    assert(!memcmp(saved,disk.bytes,901120));disk.drop=0;
    /* Read-only caches still deliver a fully validated source library. */
    memset(disk.bytes,0,901120);disk.readonly=1;src.id[0]=4;
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ&&report.outcome==ALF_CACHE_UNSAVED);
    assert(alf_cache_valid_prefix(games,3)==3);disk.readonly=0;
    /* Empty and maximum-size catalogs, plus generation wrap. */
    src.count=0;assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ&&report.count==0);
    src.id[0]=5;src.count=4096;
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ&&report.count==4096);
    assert(load(&io,&src,games,0,&report)==ALF_CATALOG_READ&&report.outcome==ALF_CACHE_HIT);
    assert(!alf_cache_scan(&io,slots));active=alf_cache_match(slots,src.id);assert(active>=0);
    unsigned int previous=(unsigned int)(1-active);
    alf_cache_header_encode(disk.bytes+alf_cache_descriptor_offset(previous),previous,
        slots[previous].count,UINT32_MAX-1u,slots[previous].id);
    alf_cache_header_encode(disk.bytes+alf_cache_descriptor_offset((unsigned int)active),
        (unsigned int)active,4096,UINT32_MAX,src.id);
    assert(load(&io,&src,games,1,&report)==ALF_CATALOG_READ);
    assert(!alf_cache_scan(&io,slots));int wrapped=alf_cache_match(slots,src.id);
    assert(wrapped==1-active&&slots[wrapped].generation==1);
    /* All-zero IDs and structurally wrong descriptors are never committed. */
    memset(src.id,0,32);writes=disk.writes;
    assert(load(&io,&src,games,1,&report)==ALF_CATALOG_INVALID&&disk.writes==writes);
    assert(!memcmp(disk.bytes,saved,ALF_CACHE_DESCRIPTOR0));
    free(saved);free(games);free(disk.bytes);puts("Verified persistent cache policy, recovery, bounds and write journal");return 0;
}
