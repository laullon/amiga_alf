/* Wire the portable cache policy to the real Gotek source and Amiga disk.
 * A matching catalog header skips payload transfer; only refreshes parse/save.
 * Cache save failure is nonfatal: the validated in-memory library remains usable.
 */
#include "transport.h"
#include "cache_disk.h"
#include "splash.h"

struct alf_cache_report alf_library_cache;
struct source_context { struct alf_catalog_source_context source; struct alf_cache_disk *disk; };
static enum alf_catalog_read_result source(void *context, const struct alf_cache_descriptor *slots,
    struct alf_catalog_game *games, size_t capacity, size_t *count,
    uint8_t id[ALF_CACHE_ID_BYTES], int *slot)
{
    struct source_context *c=context;
    enum alf_catalog_read_result result=alf_df0_catalog_source(&c->source,slots,games,capacity,count,id,slot);
    /* Raw DA may change the device's media token. Its exit has independently
     * verified the same launcher; refresh the token before ordinary reads. */
    if ((result==ALF_CATALOG_READ || result==ALF_CATALOG_CACHED)
        && alf_cache_disk_revalidate(c->disk)) return ALF_CATALOG_IO;
    return result;
}
static void progress(void *context,size_t complete,size_t total)
{
    (void)context;alf_splash_progress((unsigned int)complete,(unsigned int)total);
}
static void stage(void *context, enum alf_cache_stage step)
{
    (void)context;
    alf_splash_status(step==ALF_CACHE_SAVING?"SAVING GAME LIST":"OPENING SAVED LIBRARY");
}
enum alf_catalog_read_result alf_df0_load_library(struct IOStdReq *boot,
    struct alf_catalog_game *games, size_t capacity, size_t *count, int force,
    void (*on_reading)(void))
{
    struct alf_cache_disk disk;struct alf_cache_io io;
    if (alf_cache_disk_open(&disk,boot,0)) return ALF_CATALOG_MEMORY;
    alf_cache_disk_io(&disk,&io);io.stage=stage;io.progress=progress;
    struct source_context c={{boot,on_reading,alf_splash_progress},&disk};
    enum alf_catalog_read_result result=alf_cache_library(&io,source,&c,games,capacity,force,&alf_library_cache);
    *count=result==ALF_CATALOG_READ?alf_library_cache.count:0;
    alf_cache_disk_close(&disk);
    return result;
}
