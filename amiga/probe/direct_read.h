#ifndef ALF_DIRECT_READ_H
#define ALF_DIRECT_READ_H

#include "alf_da.h"
#ifdef ALF_USB_CATALOG
#include <exec/types.h>
#include "alf_catalog.h"
#endif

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

/* A NULL target keeps the fixture or read-only behavior of the build. */
enum probe_result alf_probe_df0(struct IOStdReq *boot_io, struct alf_da_status *status,
                                enum remount_result *remount, enum swap_result *swap,
                                const struct alf_launch_target *target);

#if defined(ALF_GOTEK_BOOT) || defined(ALF_GOTEK_LAUNCHER)
void alf_reboot(void) __attribute__((noreturn));
void alf_reboot_after_mount(void) __attribute__((noreturn));
#endif

#ifdef ALF_USB_CATALOG
struct alf_catalog_timing {
    ULONG seek_in, direct_access, seek_out, total;
};

enum alf_catalog_read_result alf_df0_read_catalog(struct IOStdReq *boot_io, char *text,
                                                 size_t capacity, size_t *length,
                                                 const volatile ULONG *frame_counter,
                                                 struct alf_catalog_timing *timing);
#endif

#ifdef ALF_GOTEK_BOOT
int alf_boot_target_mounted(struct IOStdReq *boot_io);
#endif

#endif
