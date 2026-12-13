/* The benchmark now exercises the SAME ID-only cache controller and KS1.3
 * disk adapter as production. The source ID is a tiny emulator-only fixture;
 * successful Gotek DA/FAT freshness lookup remains a hardware measurement.
 * No body CRC is executed by the guest during a normal cache-hit load. */
#include "adf_cache_benchmark.h"
#include "alf_catalog_cache.h"
#include "../flashfloppy/cache_disk.h"
#include "../flashfloppy/transport.h"
#include <exec/memory.h>
#include <proto/exec.h>

struct alf_cache_benchmark_report alf_cache_benchmark={.magic=0x41444331};
struct alf_cache_write_report alf_cache_write_report={.magic=0x41435732};
static const uint8_t fixture_id[ALF_CACHE_ID_BYTES]={
#include "alf_adf_cache_id.inc"
};
static enum alf_catalog_read_result source(void *context,const struct alf_cache_descriptor *slots,
    struct alf_catalog_game *games,size_t capacity,size_t *count,uint8_t id[32],int *slot)
{
    (void)context;(void)games;(void)capacity;(void)count;
    for (unsigned int i=0;i<32;i++) id[i]=fixture_id[i];
    *slot=alf_cache_match(slots,id);
    return *slot>=0?ALF_CATALOG_CACHED:ALF_CATALOG_MISSING;
}
int alf_benchmark_read_adf(struct IOStdReq *boot,struct alf_catalog_game *games,
                           uint32_t (*clock)(void))
{
    struct alf_cache_benchmark_report *r=&alf_cache_benchmark;
    struct alf_cache_disk disk;struct alf_cache_io io;struct alf_cache_report cache;
    uint32_t start=clock();uint8_t *bytes=(uint8_t *)games;
    r->records_address=(uint32_t)games;
    for (unsigned int i=0;i<8;i++) { bytes[(int)i-8]=0xa5;bytes[ALF_ADF_CACHE_GAMES*74+i]=0x5a; }
    if (alf_cache_disk_open(&disk,boot,clock)) { r->failure=__LINE__;return -1; }
    alf_cache_disk_io(&disk,&io);io.clock=clock;io.validation_ticks=&r->validate_lines;io.unpack_ticks=&r->unpack_lines;
    enum alf_catalog_read_result result=alf_cache_library(&io,source,0,games,ALF_ADF_CACHE_GAMES,0,&cache);
    r->records=cache.count;r->payload_bytes=cache.count*74;r->verified_entries=cache.count;
    r->source_calls=cache.source_calls;r->stored_bytes=cache.stored_bytes;r->codec=cache.codec;
    alf_library_cache.outcome=cache.outcome;
    r->source_slot=cache.slot;r->source_generation=cache.generation;
    r->read_calls=disk.read_calls;r->read_bytes=disk.read_bytes;
    r->read_lines=disk.read_ticks;r->copy_lines=disk.copy_ticks;
    r->body_crc_checked=0;r->crc_lines=0;
    if (result!=ALF_CATALOG_READ || cache.outcome!=ALF_CACHE_HIT || cache.count!=ALF_ADF_CACHE_GAMES)
        r->failure=__LINE__;
    r->canaries=1;
    for (unsigned int i=0;i<8;i++) if (bytes[(int)i-8]!=0xa5 || bytes[ALF_ADF_CACHE_GAMES*74+i]!=0x5a) {
        r->canaries=0;r->failure=__LINE__;
    }
    alf_cache_disk_close(&disk);r->load_lines=clock()-start;
    r->free_chip=AvailMem(MEMF_CHIP);r->free_public=AvailMem(MEMF_PUBLIC);
    return r->failure?-1:(int)cache.count;
}

/* Invoked only after the final standard UI debugger checkpoint. The host
 * resumes into this extra test only with --adf-cache-write-test, using a COPY
 * of the generated image and writable_floppy_images=1. Normal smoke quits. */
void alf_benchmark_write_adf(struct IOStdReq *boot,struct alf_catalog_game *games,
                             uint32_t (*clock)(void))
{
    struct alf_cache_write_report *r=&alf_cache_write_report;
    struct alf_cache_disk disk;struct alf_cache_io io;struct alf_cache_descriptor slots[2];
    if (alf_cache_disk_open(&disk,boot,clock)) { r->failure=__LINE__;return; }
    alf_cache_disk_io(&disk,&io);
    if (alf_cache_scan(&io,slots) || alf_cache_store(&io,slots,fixture_id,games,ALF_ADF_CACHE_GAMES,ALF_ADF_CACHE_GAMES,&r->verified_bytes)
        || alf_cache_scan(&io,slots)) { r->failure=__LINE__;goto done; }
    int slot=alf_cache_match(slots,fixture_id);
    if (slot<0 || alf_cache_load(&io,&slots[slot],games,ALF_ADF_CACHE_GAMES)) { r->failure=__LINE__;goto done; }
    r->source_slot=(uint32_t)slot;r->generation=slots[slot].generation;r->records=slots[slot].count;
done:
    r->read_calls=disk.read_calls;r->write_calls=disk.write_calls;
    r->read_bytes=disk.read_bytes;r->write_bytes=disk.write_bytes;
    alf_cache_disk_close(&disk);
}

/* Verify every prepared record's actual UI-to-launch mapping after timing.
 * Passing targets across a translation unit also keeps the production-sized
 * 4096-entry target array live: the optimizer must not remove unused emulator
 * stores and accidentally make this benchmark's 1 MiB allocation easier. */
int alf_benchmark_targets_ok(const struct alf_launch_target *targets,
                             const struct alf_catalog_game *games)
{
    if (!targets || !games) return 0;
    for (unsigned int i = 0; i < ALF_ADF_CACHE_GAMES; i++) {
        if (targets[i].name != games[i].image || targets[i].folder != (games[i].folder[0]?games[i].folder:0)
            || targets[i].cylinder_crc != games[i].crc
            || targets[i].sample_sector != games[i].sample_sector
            || targets[i].sample_crc != games[i].sample_crc) return 0;
    }
    alf_cache_benchmark.targets_verified = ALF_ADF_CACHE_GAMES;
    return 1;
}
