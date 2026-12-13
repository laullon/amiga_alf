/* Ordinary Amiga floppy I/O for the reserved catalog cache, not raw USB FAT
 * writes. The source probe releases disk.resource before these callbacks run.
 * An 11 KiB Chip bounce buffer covers Kickstart 1.3's memory restriction.
 */
#include "cache_disk.h"
#include "alf_preferences.h"
#include "alf_profile.h"
#include <exec/memory.h>
#include <proto/exec.h>

enum { CHUNK=22*512 };
static int clear(void *context)
{
    struct alf_cache_disk *d=context;
    d->request.iotd_Req.io_Command=CMD_CLEAR;
    return DoIO((struct IORequest *)&d->request)?-1:0;
}
int alf_cache_disk_revalidate(struct alf_cache_disk *d)
{
    d->request.iotd_Req.io_Command=TD_CHANGENUM;
    if (DoIO((struct IORequest *)&d->request)) return -1;
    d->request.iotd_Count=d->request.iotd_Req.io_Actual;
    return clear(d);
}
static int transfer(struct alf_cache_disk *d, uint32_t offset, void *memory, size_t length, int writing)
{
    if ((offset&511u)||(length&511u)||offset>ALF_CACHE_IMAGE_BYTES
        ||length>ALF_CACHE_IMAGE_BYTES-offset) return -1;
    uint8_t *bytes=memory;
    while (length) {
        size_t take=length>CHUNK?CHUNK:length;
        int direct=(TypeOfMem(bytes)&MEMF_CHIP)!=0;
        void *buffer=direct?(void *)bytes:(void *)d->chip;
        if (writing && !direct) CopyMem(bytes,buffer,(ULONG)take);
        d->request.iotd_Req.io_Command=writing?ETD_WRITE:ETD_READ;
        d->request.iotd_Req.io_Data=buffer;
        d->request.iotd_Req.io_Offset=offset;
        d->request.iotd_Req.io_Length=(ULONG)take;
#ifdef ALF_PROFILE_ENABLED
        unsigned int parent=writing?ALF_P_OTHER:alf_profile_enter(ALF_P_BOOT_READ);
#endif
        uint32_t start=d->clock?d->clock():0;
        int error=DoIO((struct IORequest *)&d->request);
        if (!writing && d->clock) d->read_ticks+=d->clock()-start;
#ifdef ALF_PROFILE_ENABLED
        if (!writing) alf_profile_leave(parent);
#endif
        if (writing) { d->write_calls++;if (!error) d->write_bytes+=(uint32_t)take; }
        else { d->read_calls++;d->read_bytes+=d->request.iotd_Req.io_Actual; }
        if (error || (!writing && d->request.iotd_Req.io_Actual!=take)) return -1;
        if (!writing && !direct) {
            uint32_t copy_start=d->clock?d->clock():0;
            CopyMem(buffer,bytes,(ULONG)take);
            if (d->clock) d->copy_ticks+=d->clock()-copy_start;
        }
        bytes+=take;offset+=(uint32_t)take;length-=take;
    }
    return 0;
}
static int read_bytes(void *d, uint32_t offset, void *memory, size_t length)
{ return transfer(d,offset,memory,length,0); }
static int allowed_write(uint32_t offset, size_t length)
{
    if (alf_preferences_write_allowed(offset,length)) return 1;
    if (length==512 && (offset==ALF_CACHE_DESCRIPTOR0 || offset==ALF_CACHE_DESCRIPTOR1)) return 1;
    for (unsigned int slot=0;slot<2;slot++) {
        uint32_t base=alf_cache_data_offset(slot),size=ALF_CACHE_MAX_GAMES*ALF_CACHE_RECORD_BYTES;
        if (offset>=base && offset-base<=size && length<=size-(offset-base)) return 1;
    }
    return 0;
}
static int identity(struct alf_cache_disk *d)
{
    static const char marker[]="A.L.F. LAUNCHER IMAGE V1";
    if (alf_cache_disk_revalidate(d)||transfer(d,0,d->chip,1024,0)) return -1;
    const uint8_t *p=d->chip;
    if (p[0]!='D'||p[1]!='O'||p[2]!='S'||p[3]) return -1;
    uint32_t size=((uint32_t)p[16]<<24)|((uint32_t)p[17]<<16)|((uint32_t)p[18]<<8)|p[19];
    if (!size || size>ALF_CACHE_DESCRIPTOR0-512) return -1;
    for (unsigned int i=0;i<sizeof(marker)-1;i++)
        if (p[512-(sizeof(marker)-1)+i]!=(uint8_t)marker[i]) return -1;
    d->checked_write=1;
    return 0;
}
static int write_bytes(void *context, uint32_t offset, const void *memory, size_t length)
{
    struct alf_cache_disk *d=context;
    if (!allowed_write(offset,length) || (!d->checked_write && identity(d))) return -1;
    /* ETD_WRITE rejects a disk-change after the checked launcher identity.
     * Never refresh the token in the middle of a save transaction. */
    return transfer(d,offset,(void *)memory,length,1);
}
static int sync(void *context)
{
    struct alf_cache_disk *d=context;
    d->request.iotd_Req.io_Command=ETD_UPDATE;
    if (DoIO((struct IORequest *)&d->request)) return -1;
    return clear(d);
}
int alf_cache_disk_open(struct alf_cache_disk *d, struct IOStdReq *boot,
                         uint32_t (*clock)(void))
{
    uint8_t *bytes=(uint8_t *)d;
    for (size_t i=0;i<sizeof(*d);i++) bytes[i]=0;
    d->clock=clock;
    d->chip=AllocMem(CHUNK,MEMF_CHIP);
    if (!d->chip) return -1;
    d->request.iotd_Req.io_Message.mn_Node.ln_Type=NT_REPLYMSG;
    d->request.iotd_Req.io_Message.mn_ReplyPort=boot->io_Message.mn_ReplyPort;
    d->request.iotd_Req.io_Message.mn_Length=sizeof(d->request);
    if (OpenDevice((CONST_STRPTR)"trackdisk.device",0,(struct IORequest *)&d->request,0)) {
        alf_cache_disk_close(d);return -1;
    }
    d->opened=1;
    if (d->request.iotd_Req.io_Unit!=boot->io_Unit || alf_cache_disk_revalidate(d)) {
        alf_cache_disk_close(d);return -1;
    }
    return 0;
}
void alf_cache_disk_close(struct alf_cache_disk *d)
{
    if (d->opened) {
        d->request.iotd_Req.io_Command=TD_MOTOR;d->request.iotd_Req.io_Length=0;
        (void)DoIO((struct IORequest *)&d->request);
        CloseDevice((struct IORequest *)&d->request);d->opened=0;
    }
    if (d->chip) { FreeMem(d->chip,CHUNK);d->chip=0; }
}
static void *cache_allocate(size_t size) { return AllocMem((ULONG)size,MEMF_PUBLIC); }
static void cache_release(void *memory,size_t size) { FreeMem(memory,(ULONG)size); }
void alf_cache_disk_io(struct alf_cache_disk *d, struct alf_cache_io *io)
{
    io->context=d;io->read=read_bytes;io->write=write_bytes;io->sync=sync;
    io->clear=clear;io->stage=0;io->clock=0;io->validation_ticks=0;
    io->allocate=cache_allocate;io->release=cache_release;io->unpack_ticks=0;io->progress=0;
}
