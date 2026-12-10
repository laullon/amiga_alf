/* Small copy-on-write settings pages. A favourite edit touches one 512-byte
 * page and one 512-byte directory root, after the UI has already redrawn.
 * The root selects a checked page copy; commit the root last. Any I/O failure
 * blocks more writes until reload, including uncertain final-commit readback.
 */
#include "alf_preferences.h"
#include "alf_cache_checks.h"
static const uint8_t root_magic[8]={'A','L','F','P','R','E','F','1'};
static const uint8_t page_magic[8]={'A','L','F','P','A','G','E','1'};
static void zero(uint8_t *p,size_t n) { while(n--) *p++=0; }
static void copy(uint8_t *p,const uint8_t *q,size_t n) { while(n--) *p++=*q++; }
static int equal(const uint8_t *p,const uint8_t *q,size_t n)
{ while(n--) if(*p++!=*q++) return 0;return 1; }
static uint32_t be32(const uint8_t *p)
{ return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3]; }
static void put32(uint8_t *p,uint32_t n)
{ p[0]=(uint8_t)(n>>24);p[1]=(uint8_t)(n>>16);p[2]=(uint8_t)(n>>8);p[3]=(uint8_t)n; }
static int bit(const uint8_t *p,unsigned int i) { return (p[i/8]>>(i%8))&1u; }
static void assign(uint8_t *p,unsigned int i,int value)
{ if(value) p[i/8]|=(uint8_t)(1u<<(i%8));else p[i/8]&=(uint8_t)~(1u<<(i%8)); }
static int newer(uint32_t a,uint32_t b)
{ return a!=b && (uint32_t)(a-b)<UINT32_C(0x80000000); }
static uint32_t root_offset(unsigned int side) { return side?ALF_PREF_ROOT1:ALF_PREF_ROOT0; }
static uint32_t page_offset(unsigned int page,unsigned int side)
{ return ALF_PREF_DATA0+side*ALF_PREF_BANK_BYTES+page*512ul; }
int alf_preferences_write_allowed(uint32_t offset,size_t length)
{
    if(length!=512 || (offset&511u)) return 0;
    return offset==ALF_PREF_ROOT0 || offset==ALF_PREF_ROOT1
        || (offset>=ALF_PREF_DATA0 && offset-ALF_PREF_DATA0<2*ALF_PREF_BANK_BYTES);
}
void alf_preferences_init(struct alf_preferences *p)
{ zero((uint8_t *)p,sizeof(*p));p->root=-1; }
static int root_valid(const uint8_t h[512])
{
    if(!equal(h,root_magic,8) || be32(h+8)!=1 || !be32(h+12)
        || alf_cache_crc32(h,508)!=be32(h+508)) return 0;
    for(unsigned int i=ALF_PREF_PAGES;i<ALF_PREF_BITS*8;i++)
        if(bit(h+16,i)||bit(h+35,i)) return 0;
    for(unsigned int i=0;i<ALF_PREF_PAGES;i++) if(bit(h+35,i)&&!bit(h+16,i)) return 0;
    for(unsigned int i=54;i<508;i++) if(h[i]) return 0;
    return 1;
}
static int name_valid(const uint8_t *key,int required)
{
    unsigned int length=0;
    while(length<8 && key[length]) {
        uint8_t c=key[length++];
        if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_')) return 0;
    }
    if(required && !length) return 0;
    while(length<8) if(key[length++]) return 0;
    return 1;
}
static int page_valid(const uint8_t h[512],unsigned int page)
{
    if(!equal(h,page_magic,8) || be32(h+8)!=page || be32(h+12)
        || alf_cache_crc32(h,508)!=be32(h+508)) return 0;
    for(unsigned int i=492;i<508;i++) if(h[i]) return 0;
    for(unsigned int i=0;i<ALF_PREF_PER_PAGE;i++) {
        const uint8_t *r=h+16+i*17;
        if(r[16]>3) return 0;
        if(r[16]==1 || r[16]==2) {
            if(!name_valid(r,0)||!name_valid(r+8,1)) return 0;
        } else for(unsigned int j=0;j<16;j++) if(r[j]) return 0;
    }
    return 1;
}
int alf_preferences_load(struct alf_preferences *p,const struct alf_cache_io *io)
{
    uint8_t h[512];int error=0;
    alf_preferences_init(p);
    if(!io || !io->read || (io->clear && io->clear(io->context))) { p->blocked=1;return -1; }
    for(unsigned int side=0;side<2;side++) {
        if(io->read(io->context,root_offset(side),h,512)) { error=1;continue; }
        if(root_valid(h) && (p->root<0 || newer(be32(h+12),p->generation))) {
            p->generation=be32(h+12);p->root=(int)side;
            copy(p->used,h+16,ALF_PREF_BITS);copy(p->side,h+35,ALF_PREF_BITS);
        }
    }
    /* Read each physical bank in order, avoiding a long seek for every page
     * when current copies happen to alternate between the two banks. */
    for(unsigned int side=0;side<2;side++) for(unsigned int page=0;page<ALF_PREF_PAGES;page++) {
        if(!bit(p->used,page) || bit(p->side,page)!=(int)side) continue;
        uint8_t *data=p->pages[page];
        if(io->read(io->context,page_offset(page,side),data,512) || !page_valid(data,page)) {
            /* Tombstones preserve probe chains through a missing page. Keep
             * other readable overrides, but never overwrite an uncertain set. */
            zero(data,512);
            for(unsigned int i=0;i<ALF_PREF_PER_PAGE;i++) data[16+i*17+16]=3;
            error=1;
        }
    }
    p->blocked=error;return error?-1:0;
}
static int key_for(const char *folder,const char *image,uint8_t key[16])
{
    zero(key,16);unsigned int i=0;
    if(folder) { while(i<8 && folder[i]) { key[i]=(uint8_t)folder[i];i++; }if(folder[i]) return -1; }
    i=0;while(i<8 && image[i] && image[i]!='.') { key[8+i]=(uint8_t)image[i];i++; }
    if(image[i]!='.'||image[i+1]!='A'||image[i+2]!='D'||image[i+3]!='F'||image[i+4]) return -1;
    return name_valid(key,0)&&name_valid(key+8,1)?0:-1;
}
static const uint8_t *record(const struct alf_preferences *p,unsigned int slot)
{ return p->pages[slot/ALF_PREF_PER_PAGE]+16+(slot%ALF_PREF_PER_PAGE)*17; }
/* Open addressing stores exact identities; the CRC is only a hash index.
 * Collisions compare all 16 bytes, so two game paths never share a preference. */
static int find(const struct alf_preferences *p,const uint8_t key[16],int *free_slot)
{
    unsigned int start=alf_cache_crc32(key,16)%ALF_PREF_SLOTS;
    *free_slot=-1;
    for(unsigned int step=0;step<ALF_PREF_SLOTS;step++) {
        unsigned int slot=start+step;if(slot>=ALF_PREF_SLOTS) slot-=ALF_PREF_SLOTS;
        const uint8_t *r=record(p,slot);
        if((r[16]==1||r[16]==2) && equal(r,key,16)) return (int)slot;
        if((r[16]==0||r[16]==3) && *free_slot<0) *free_slot=(int)slot;
        if(!r[16]) break;
    }
    return -1;
}
int alf_preferences_get(const struct alf_preferences *p,const char *folder,const char *image,unsigned int *value)
{
    uint8_t key[16];int unused;
    if(key_for(folder,image,key)) return 0;
    int slot=find(p,key,&unused);
    if(slot<0) return 0;
    *value=record(p,(unsigned int)slot)[16]-1u;return 1;
}
int alf_preferences_set(struct alf_preferences *p,const char *folder,const char *image,unsigned int value)
{
    uint8_t key[16];int available;
    if(value>1 || key_for(folder,image,key)) return -1;
    int slot=find(p,key,&available);
    if(slot>=0 && record(p,(unsigned int)slot)[16]==value+1u) return 0;
    if(slot<0) slot=available;
    if(slot<0) return -1;
    unsigned int page=(unsigned int)slot/ALF_PREF_PER_PAGE;
    uint8_t *r=p->pages[page]+16+((unsigned int)slot%ALF_PREF_PER_PAGE)*17;
    copy(r,key,16);r[16]=(uint8_t)(value+1u);p->revision[page]++;assign(p->dirty,page,1);return 1;
}
int alf_preferences_pending(const struct alf_preferences *p)
{ for(unsigned int i=0;i<ALF_PREF_BITS;i++) if(p->dirty[i]) return 1;return 0; }
static int checked_write(const struct alf_cache_io *io,uint32_t offset,const uint8_t data[512])
{
    uint8_t actual[512];
    return io->write(io->context,offset,data,512)||io->sync(io->context)
        ||io->read(io->context,offset,actual,512)||!equal(data,actual,512)?-1:0;
}
int alf_preferences_prepare(const struct alf_preferences *p,struct alf_preferences_job *job)
{
    if(!alf_preferences_pending(p)) return 0;
    if(p->blocked) return -1;
    unsigned int page=0;while(!bit(p->dirty,page)) page++;
    job->index=page;job->revision=p->revision[page];
    job->side=bit(p->used,page)?1u-(unsigned int)bit(p->side,page):0u;
    copy(job->page,p->pages[page],512);copy(job->page,page_magic,8);
    put32(job->page+8,page);put32(job->page+12,0);
    put32(job->page+508,alf_cache_crc32(job->page,508));
    zero(job->header,512);copy(job->header,root_magic,8);put32(job->header+8,1);
    job->generation=p->generation+1u;if(!job->generation) job->generation=1;
    put32(job->header+12,job->generation);
    copy(job->header+16,p->used,ALF_PREF_BITS);copy(job->header+35,p->side,ALF_PREF_BITS);
    assign(job->header+16,page,1);assign(job->header+35,page,(int)job->side);
    put32(job->header+508,alf_cache_crc32(job->header,508));
    job->root=p->root<0?0u:1u-(unsigned int)p->root;
    job->page_offset=page_offset(page,job->side);job->root_offset=root_offset(job->root);
    return 1;
}
int alf_preferences_write_job(const struct alf_preferences_job *job,const struct alf_cache_io *io)
{
    if(!io || !io->write || !io->sync || !io->read) return -1;
    return checked_write(io,job->page_offset,job->page)
        ||checked_write(io,job->root_offset,job->header)?-1:0;
}
void alf_preferences_finish(struct alf_preferences *p,const struct alf_preferences_job *job,int result)
{
    if(result) { p->blocked=1;return; }
    copy(p->used,job->header+16,ALF_PREF_BITS);copy(p->side,job->header+35,ALF_PREF_BITS);
    p->root=(int)job->root;p->generation=job->generation;
    if(p->revision[job->index]==job->revision) assign(p->dirty,job->index,0);
}
int alf_preferences_save_one(struct alf_preferences *p,const struct alf_cache_io *io)
{
    struct alf_preferences_job job;int prepared=alf_preferences_prepare(p,&job);
    if(prepared<=0) return prepared;
    int result=alf_preferences_write_job(&job,io);alf_preferences_finish(p,&job,result);
    return result?-1:1;
}
