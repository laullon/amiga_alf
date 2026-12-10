#ifndef ALF_CACHE_DISK_H
#define ALF_CACHE_DISK_H
#include "alf_catalog_cache.h"
#include <devices/trackdisk.h>

/* KS1.3-compatible synchronous adapter. Own request, shared task reply port.
 * ETD operations pin each read/write transaction to a disk-change count.
 * Full identity/layout verification is deferred until the first WRITE. */
struct alf_cache_disk {
    struct IOExtTD request;
    uint8_t *chip;
    unsigned int opened, checked_write;
    uint32_t (*clock)(void);
    uint32_t read_calls, read_bytes, write_calls, write_bytes, read_ticks, copy_ticks;
};
int alf_cache_disk_open(struct alf_cache_disk *, struct IOStdReq *, uint32_t (*clock)(void));
void alf_cache_disk_close(struct alf_cache_disk *);
int alf_cache_disk_revalidate(struct alf_cache_disk *);
void alf_cache_disk_io(struct alf_cache_disk *, struct alf_cache_io *);
#endif
