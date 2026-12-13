#ifndef ALF_TRANSPORT_H
#define ALF_TRANSPORT_H

#include "alf_da.h"
#include <exec/types.h>
#include "alf_catalog.h"
#include "alf_catalog_cache.h"

struct IOStdReq;

/* Keep transport, command acknowledgement and media verification separate.
 * A successful DA reply alone does not establish that the game is mounted. */
enum probe_result {
    PROBE_OK, PROBE_BOOT_DRIVE, PROBE_RESOURCE, PROBE_MEMORY, PROBE_MOTOR,
    PROBE_START_TRACK, PROBE_TIMEOUT, PROBE_NO_STATUS, PROBE_RETURN_TRACK,
    PROBE_BOOT_READ, PROBE_RESTORE_LAUNCHER
};

enum remount_result {
    REMOUNT_NOT_RUN, REMOUNT_OK, REMOUNT_READ_ERROR, REMOUNT_WRONG_DISK
};

enum swap_result {
    SWAP_NOT_SENT, SWAP_DMA_TIMEOUT, SWAP_NO_ACK, SWAP_REJECTED, SWAP_ACK
};

/* Names resolve in the current FlashFloppy directory. A non-NULL folder
 * requests directory entry/auto-insert; name identifies the expected boot ADF.
 * The two CRCs verify the mounted disk after leaving Direct Access. */
struct alf_launch_target {
    const char *name;
    uint32_t cylinder_crc;
    const char *folder;
    uint16_t sample_sector;
    uint32_t sample_crc;
};

/* target must name a game. Catalog reads use their separate API below. */
enum probe_result alf_probe_df0(struct IOStdReq *boot_io, struct alf_da_status *status,
                                enum remount_result *remount, enum swap_result *swap,
                                const struct alf_launch_target *target);

void alf_reboot(void) __attribute__((noreturn));
void alf_reboot_after_mount(void) __attribute__((noreturn));

enum alf_catalog_read_result alf_df0_read_catalog(struct IOStdReq *boot_io, struct alf_catalog_parser *parser,
                                                 void (*on_reading)(void));

struct alf_catalog_source_context {
    struct IOStdReq *boot_io;void (*on_reading)(void);
    void (*on_progress)(unsigned int,unsigned int);
};
enum alf_catalog_read_result alf_df0_catalog_source(void *, const struct alf_cache_descriptor *,
    struct alf_catalog_game *, size_t, size_t *, uint8_t[ALF_CACHE_ID_BYTES], int *);
enum alf_catalog_read_result alf_df0_load_library(struct IOStdReq *, struct alf_catalog_game *, size_t,
    size_t *, int force, void (*on_reading)(void));
extern struct alf_cache_report alf_library_cache;

#ifdef ALF_UI_SMOKE
int alf_smoke_catalog_memory(void);
void alf_smoke_seek_pacing(void);
uint32_t alf_smoke_cylinder_crc(void);
#endif
#endif
