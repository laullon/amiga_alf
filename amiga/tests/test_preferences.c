#include "alf_preferences.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct disk { uint8_t bytes[901120];unsigned int writes,fail,drop;int readonly; };
static int read_mem(void *context,uint32_t offset,void *data,size_t length)
{ struct disk *d=context;assert(offset+length<=901120);memcpy(data,d->bytes+offset,length);return 0; }
static int write_mem(void *context,uint32_t offset,const void *data,size_t length)
{
    struct disk *d=context;assert(alf_preferences_write_allowed(offset,length));d->writes++;
    if(d->readonly) return -1;
    if(d->fail==d->writes) { memcpy(d->bytes+offset,data,137);return -1; }
    if(d->drop!=d->writes) memcpy(d->bytes+offset,data,length);
    return 0;
}
static int sync_mem(void *p) { (void)p;return 0; }
static void flush(struct alf_preferences *p,const struct alf_cache_io *io)
{ while(alf_preferences_pending(p)) assert(alf_preferences_save_one(p,io)==1); }
static unsigned int get(struct alf_preferences *p,const char *folder)
{ unsigned int value=99;assert(alf_preferences_get(p,folder,"D01.ADF",&value)==1);return value; }
int main(void)
{
    struct disk *d=calloc(1,sizeof(*d));struct alf_preferences *p=malloc(sizeof(*p)),*q=malloc(sizeof(*q));
    uint8_t *saved=malloc(901120);assert(d&&p&&q&&saved);
    struct alf_cache_io io={d,read_mem,write_mem,sync_mem,sync_mem,0,0,0,0,0,0,0};
    assert(!alf_preferences_load(p,&io));unsigned int value;
    assert(!alf_preferences_get(p,"GAME","D01.ADF",&value));
    assert(alf_preferences_set(p,"GAME","D01.ADF",1)==1);
    assert(get(p,"GAME")==1 && alf_preferences_pending(p));
    flush(p,&io);assert(d->writes==2 && p->generation==1);
    assert(!alf_preferences_load(q,&io) && get(q,"GAME")==1);
    unsigned int writes=d->writes;
    assert(!alf_preferences_set(q,"GAME","D01.ADF",1));flush(q,&io);assert(d->writes==writes);
    /* OFF is an explicit override too, even if a future manifest defaults ON. */
    assert(alf_preferences_set(q,"GAME","D01.ADF",0)==1);flush(q,&io);
    assert(!alf_preferences_load(p,&io) && get(p,"GAME")==0);
    memcpy(saved,d->bytes,901120);
    /* Page and final-root torn writes both preserve a committed snapshot. */
    for(unsigned int failure=1;failure<=2;failure++) {
        memcpy(d->bytes,saved,901120);d->writes=0;d->fail=failure;
        assert(!alf_preferences_load(p,&io));assert(alf_preferences_set(p,"GAME","D01.ADF",1)==1);
        assert(alf_preferences_save_one(p,&io)<0 && p->blocked);
        unsigned int stopped=d->writes;assert(alf_preferences_save_one(p,&io)<0 && d->writes==stopped);
        d->fail=0;assert(!alf_preferences_load(q,&io) && get(q,"GAME")==0);
    }
    for(unsigned int drop=1;drop<=2;drop++) {
        memcpy(d->bytes,saved,901120);d->writes=0;d->drop=drop;
        assert(!alf_preferences_load(p,&io));assert(alf_preferences_set(p,"NEWGAME","D01.ADF",1)==1);
        assert(alf_preferences_save_one(p,&io)<0);d->drop=0;
        assert(!alf_preferences_load(q,&io) && get(q,"GAME")==0);
    }
    memcpy(d->bytes,saved,901120);assert(!alf_preferences_load(p,&io));d->readonly=1;
    assert(alf_preferences_set(p,"GAME","D01.ADF",1)==1 && alf_preferences_save_one(p,&io)<0);
    assert(get(p,"GAME")==1 && !memcmp(saved,d->bytes,901120));d->readonly=0;
    /* An edit arriving during background I/O must remain dirty. The worker
     * writes an immutable snapshot, then the UI commits only its directory. */
    memcpy(d->bytes,saved,901120);assert(!alf_preferences_load(p,&io));
    assert(alf_preferences_set(p,"GAME","D01.ADF",1)==1);
    struct alf_preferences_job job;assert(alf_preferences_prepare(p,&job)==1);
    assert(alf_preferences_set(p,"GAME","D01.ADF",0)==1);
    assert(!alf_preferences_write_job(&job,&io));alf_preferences_finish(p,&job,0);
    assert(alf_preferences_pending(p) && get(p,"GAME")==0);
    assert(!alf_preferences_load(q,&io) && get(q,"GAME")==1);
    flush(p,&io);assert(!alf_preferences_load(q,&io) && get(q,"GAME")==0);
    /* Exact identities survive arbitrary record order/title/genre changes;
     * different folders or ADF stems remain separate even under collisions. */
    memset(d->bytes,0,901120);assert(!alf_preferences_load(p,&io));
    char folder[9];
    for(unsigned int i=0;i<ALF_PREF_SLOTS;i++) {
        snprintf(folder,sizeof(folder),"G%07u",i);
        assert(alf_preferences_set(p,folder,"D01.ADF",i&1)==1);
    }
    assert(alf_preferences_set(p,"EXTRA","D01.ADF",1)<0);flush(p,&io);
    assert(!alf_preferences_load(q,&io));
    for(unsigned int i=ALF_PREF_SLOTS;i;i--) {
        snprintf(folder,sizeof(folder),"G%07u",i-1);assert(get(q,folder)==((i-1)&1u));
    }
    assert(!alf_preferences_get(q,"G0000001","D02.ADF",&value));
    assert(alf_preferences_set(q,"BAD-NAME","D01.ADF",1)<0);
    assert(alf_preferences_set(q,"GOOD","X.HFE",1)<0);
    assert(alf_preferences_set(q,"GOOD","D01.ADF",2)<0);
    /* A broken referenced page blocks writes; it cannot truncate other probe
     * chains or cause an unchecked replacement of the user's saved data. */
    d->bytes[ALF_PREF_DATA0+32]^=0x40;
    assert(alf_preferences_load(q,&io)<0 && q->blocked);
    for(unsigned int i=0;i<901120;i++) if(!alf_preferences_write_allowed(i&~511u,512)) assert(d->bytes[i]==0);
    assert(!alf_preferences_write_allowed(ALF_CACHE_DATA0,512));
    assert(!alf_preferences_write_allowed(0,512));
    assert(!alf_preferences_write_allowed(ALF_PREF_DATA0+1,512));
    assert(!alf_preferences_write_allowed(ALF_PREF_DATA0,1024));
    free(saved);free(p);free(q);free(d);
    puts("Verified persistent favourite overrides, full capacity, collisions, torn writes and reserved bounds");return 0;
}
