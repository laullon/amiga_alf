/* DA diagnostics for an Amiga booted from a Gotek in DF0. */
#include <devices/trackdisk.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <hardware/adkbits.h>
#include <hardware/cia.h>
#include <hardware/custom.h>
#include <hardware/dmabits.h>
#include <hardware/intbits.h>
#include <proto/disk.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <resources/disk.h>

#include "alf_mfm.h"
#ifdef ALF_GOTEK_GAMES
#include "alf_adf.h"
#endif
#include "direct_read.h"

struct DiskResource *DiskBase;
static volatile struct Custom *const custom = (volatile struct Custom *)0xdff000;
static volatile struct CIA *const ciaa = (volatile struct CIA *)0xbfe001;
static volatile struct CIA *const ciab = (volatile struct CIA *)0xbfd000;

enum {
    DA_CYLINDER = 255,
    CAPTURE_WORDS = 8192,
    BOOT_BLOCK_BYTES = 1024,
    BUFFER_BYTES = CAPTURE_WORDS * sizeof(uint16_t) + BOOT_BLOCK_BYTES,
    DMA_TIMEOUT_FRAMES = 36,
    DISK_IRQS = INTF_DSKSYNC | INTF_DSKBLK,
    DISK_CONTROL = ADKF_WORDSYNC | ADKF_MSBSYNC | ADKF_FAST | ADKF_MFMPREC
                   | ADKF_PRECOMP0 | ADKF_PRECOMP1,
    DRIVE_SELECTS = CIAF_DSKSEL0 | CIAF_DSKSEL1 | CIAF_DSKSEL2 | CIAF_DSKSEL3
};

static void frames(unsigned int count)
{
    while (count--)
        WaitTOF();
}

#if defined(ALF_GOTEK_BOOT) || defined(ALF_GOTEK_LAUNCHER)
void alf_reboot_after_mount(void)
{
    frames(60);
    alf_reboot();
}
#endif

static int track_zero(void)
{
    return !(ciaa->ciapra & CIAF_DSKTRACK0);
}

static void step(void)
{
    ciab->ciaprb &= ~CIAF_DSKSTEP;
    (void)ciab->ciaprb;  /* hold STEP low across CIA bus cycles */
    ciab->ciaprb |= CIAF_DSKSTEP;
#ifdef ALF_FAST_SEEK
    /* Counting scanlines avoids borrowing a CIA timer. Discarding the
     * partial first line leaves at least 64 complete PAL or NTSC lines. */
    UWORD previous = custom->vhposr & 0xff00u;
    unsigned int lines = 65;
    while (lines) {
        UWORD line = custom->vhposr & 0xff00u;
        if (line != previous) {
            previous = line;
            lines--;
        }
    }
#else
    WaitTOF();
#endif
}

static int wait_disk_dma(void)
{
    unsigned int frame;
    for (frame = 0; frame < DMA_TIMEOUT_FRAMES; frame++) {
        if (custom->intreqr & INTF_DSKBLK)
            break;
        WaitTOF();
    }
    custom->dsklen = DSKDMAOFF;
    return frame < DMA_TIMEOUT_FRAMES;
}

static int capture(uint16_t *words)
{
    const UWORD length = 0x8000u | CAPTURE_WORDS; /* DMA enabled, write bit clear. */
    custom->adkcon = DISK_CONTROL;
    custom->adkcon = ADKF_SETCLR | ADKF_FAST | ADKF_WORDSYNC;
    custom->dsksync = 0x4489;
    custom->intreq = DISK_IRQS;
    custom->dskpt = words;
    custom->dsklen = length;
    custom->dsklen = length;
    return wait_disk_dma();
}

#ifdef ALF_GOTEK_SWAP
/* Commands are sent only to virtual sector zero after a valid status reply. */
static enum swap_result send_command(uint16_t *words, const uint8_t *payload, uint8_t command_count,
                                     struct alf_da_status *reply)
{
    const UWORD length = 0xc000u | ALF_MFM_COMMAND_WORDS;
    unsigned int attempt;

    if (alf_mfm_command(words, CAPTURE_WORDS, payload))
        return SWAP_NOT_SENT;

    custom->intreq = DISK_IRQS;
    custom->adkcon = DISK_CONTROL;
    custom->adkcon = ADKF_SETCLR | ADKF_FAST | ADKF_MFMPREC;
    custom->dskpt = words;
    custom->dsklen = length;
    custom->dsklen = length;
    if (!wait_disk_dma())
        return SWAP_DMA_TIMEOUT;

    frames(2);
    for (attempt = 0; attempt < 2; attempt++) {
        if (capture(words) && alf_mfm_status(words, CAPTURE_WORDS, reply) == 0
            && reply->command_count == (uint8_t)(command_count + 1))
            return reply->command_status == 0 ? SWAP_ACK : SWAP_REJECTED;
    }
    return SWAP_NO_ACK;
}

static enum swap_result select_target(uint16_t *words, uint8_t command_count, const char *name)
{
    uint8_t payload[ALF_DA_SECTOR_SIZE];
    struct alf_da_status reply;
    if (alf_da_encode_name(payload, sizeof(payload), name))
        return SWAP_NOT_SENT;
    return send_command(words, payload, command_count, &reply);
}

#endif

struct catalog_request;
#ifdef ALF_USB_CATALOG
struct catalog_request {
    char *text;
    size_t capacity, *length;
    enum alf_catalog_read_result result;
    const volatile ULONG *frame_counter;
    struct alf_catalog_timing *timing;
};

struct da_window {
    uint16_t *words;
    uint32_t base;
    uint8_t command_count;
    int cached;
};

/* SET_LBA maps eight USB sectors into DA sectors 1..8; sector 0 remains
 * the command/status channel. Cached captures are valid only for this base. */
static int read_usb_sector(void *context, uint32_t lba, uint8_t *sector)
{
    struct da_window *window = context;
    uint32_t base = lba & ~UINT32_C(7);
    uint8_t index = (uint8_t)(lba - base + 1);
    unsigned int attempt;

    if (!window->cached || base != window->base) {
        uint8_t command[ALF_DA_SECTOR_SIZE];
        struct alf_da_status reply;
        window->cached = 0;
        if (alf_da_encode(command, sizeof(command), ALF_DA_SET_LBA, base)
            || send_command(window->words, command, window->command_count, &reply) != SWAP_ACK
            || reply.lba != base || reply.data_sectors != 8)
            return -1;
        window->command_count = reply.command_count;
        window->base = base;
        /* Read a fresh revolution after the firmware has acknowledged the LBA. */
    } else if (alf_mfm_sector(window->words, CAPTURE_WORDS, index, sector) == 0) {
        return 0;
    }

    for (attempt = 0; attempt < 2; attempt++) {
        if (capture(window->words) && alf_mfm_sector(window->words, CAPTURE_WORDS, index, sector) == 0) {
            window->cached = 1;
            return 0;
        }
    }
    return -1;
}
#endif

/* Own the controller via disk.resource before calling. Trackdisk is idle
 * while CIAB steps to virtual cylinder 255 and Paula captures raw MFM.
 * Always seek back and release motor/DMA before returning to OS disk I/O. */
static enum probe_result read_status(uint16_t *words, struct alf_da_status *status,
                                     enum swap_result *swap, const struct alf_launch_target *target,
                                     struct catalog_request *catalog)
{
    unsigned int cylinder, attempt;
    UWORD original_disk_control = custom->adkconr & DISK_CONTROL;
    UBYTE saved_port = ciab->ciaprb;
    UBYTE idle = saved_port | DRIVE_SELECTS | CIAF_DSKMOTOR | CIAF_DSKSTEP;
    enum probe_result result = PROBE_START_TRACK;

#ifndef ALF_GOTEK_SWAP
    (void)swap;
    (void)target;
#endif
#ifndef ALF_USB_CATALOG
    (void)catalog;
#endif
    custom->intena = DISK_IRQS;
    custom->dmacon = DMAF_SETCLR | DMAF_DISK;
    custom->dsklen = DSKDMAOFF;
    ciab->ciaprb = idle;
    ciab->ciaprb = (idle | CIAF_DSKSIDE) & ~CIAF_DSKMOTOR;
    ciab->ciaprb &= ~CIAF_DSKSEL0;  /* latch motor on, select side 0 */
    frames(32);
    if (track_zero()) {
#ifdef ALF_USB_CATALOG
        const volatile ULONG *clock = catalog ? catalog->frame_counter : 0;
        ULONG phase_start;
#endif
        ciab->ciaprb &= ~CIAF_DSKDIREC;
        WaitTOF();
#ifdef ALF_USB_CATALOG
        if (clock)
            phase_start = *clock;
#endif
        for (cylinder = 0; cylinder < DA_CYLINDER; cylinder++)
            step();
#ifdef ALF_USB_CATALOG
        if (clock) {
            ULONG now = *clock;
            catalog->timing->seek_in = now - phase_start;
            phase_start = now;
        }
#endif
        frames(2);

        result = PROBE_TIMEOUT;
        for (attempt = 0; attempt < 2; attempt++) {
            if (capture(words)) {
                if (alf_mfm_status(words, CAPTURE_WORDS, status) == 0) {
                    result = PROBE_OK;
#ifdef ALF_USB_CATALOG
                    if (catalog) {
                        struct da_window window = {words, 0, status->command_count, 0};
                        catalog->result = alf_catalog_read(read_usb_sector, &window, ALF_CATALOG_FAT_NAME,
                                                           catalog->text, catalog->capacity, catalog->length);
                        break;
                    }
#endif
#ifdef ALF_GOTEK_SWAP
                    const char *name = ALF_SWAP_TARGET;
                    if (target)
                        name = target->folder ? target->folder : target->name;
                    *swap = select_target(words, status->command_count, name);
#endif
                    break;
                }
                result = PROBE_NO_STATUS;
            }
        }

#ifdef ALF_USB_CATALOG
        if (clock)
            catalog->timing->direct_access = *clock - phase_start;
#endif
        ciab->ciaprb |= CIAF_DSKDIREC;
        frames(2);
#ifdef ALF_USB_CATALOG
        if (clock)
            phase_start = *clock;
#endif
        for (cylinder = 0; cylinder < DA_CYLINDER && !track_zero(); cylinder++)
            step();
#ifdef ALF_USB_CATALOG
        if (clock)
            catalog->timing->seek_out = *clock - phase_start;
#endif
        if (!track_zero())
            result = PROBE_RETURN_TRACK;
        frames(2);
    }

    /* Latch motor off before returning the controller to disk.resource. */
    ciab->ciaprb = idle;
    ciab->ciaprb = idle & ~CIAF_DSKSEL0;
    ciab->ciaprb = idle;
    custom->dsklen = DSKDMAOFF;
    custom->adkcon = DISK_CONTROL;
    custom->adkcon = ADKF_SETCLR | original_disk_control;
    custom->intreq = DISK_IRQS;
    return result;
}

static int read_disk(struct IOStdReq *io, void *buffer, ULONG offset, ULONG bytes)
{
    /* A cached boot track would give a false pass after leaving DA. */
    io->io_Command = CMD_CLEAR;
    if (DoIO((struct IORequest *)io))
        return 0;
    io->io_Command = CMD_READ;
    io->io_Data = buffer;
    io->io_Offset = offset;
    io->io_Length = bytes;
    return !DoIO((struct IORequest *)io) && io->io_Actual == bytes;
}

static int stop_motor(struct IOStdReq *io)
{
    io->io_Command = TD_MOTOR;
    io->io_Length = 0;
    return !DoIO((struct IORequest *)io);
}

static int same_boot_block(const uint8_t *actual, const uint8_t *expected)
{
    unsigned int i;
    for (i = 0; i < BOOT_BLOCK_BYTES; i++) {
        if (actual[i] != expected[i])
            return 0;
    }
    return 1;
}

#ifdef ALF_GOTEK_LAUNCHER
/* tools/build_ui.py reserves this marker at the end of boot sector zero.
 * Inspect the normal boot read, avoiding an extra seek during every launch. */
static int launcher_identity_matches(const uint8_t *boot_block)
{
    static const uint8_t identity[] = "A.L.F. LAUNCHER IMAGE V1";
    unsigned int i;
    for (i = 0; i < sizeof(identity) - 1; i++) {
        if (boot_block[512u - (sizeof(identity) - 1u) + i] != identity[i])
            return 0;
    }
    return 1;
}
#endif

static enum remount_result verify_boot_block(struct IOStdReq *io, uint8_t *actual,
                                               const uint8_t *expected)
{
    if (!read_disk(io, actual, 0, BOOT_BLOCK_BYTES))
        return REMOUNT_READ_ERROR;
    return same_boot_block(actual, expected) ? REMOUNT_OK : REMOUNT_WRONG_DISK;
}

#ifdef ALF_GOTEK_SWAP
static enum remount_result read_target_sector(struct IOStdReq *io, uint8_t *buffer)
{
    static const uint8_t expected[ALF_DA_SECTOR_SIZE] = ALF_SWAP_MARKER;
    unsigned int i;
    if (!read_disk(io, buffer, ALF_SWAP_OFFSET, sizeof(expected)))
        return REMOUNT_READ_ERROR;
    for (i = 0; i < sizeof(expected); i++) {
        if (buffer[i] != expected[i])
            return REMOUNT_WRONG_DISK;
    }
    return REMOUNT_OK;
}

#ifdef ALF_GOTEK_GAMES
/* Some game disks share cylinder zero. The catalog supplies an additional
 * sector chosen to distinguish disk one from the other declared disks. */
static enum remount_result verify_game_disk(struct IOStdReq *io, uint8_t *buffer,
                                              const struct alf_launch_target *target)
{
    if (!read_disk(io, buffer, 0, ALF_ADF_CYLINDER_BYTES))
        return REMOUNT_READ_ERROR;
    if (alf_adf_crc(buffer, ALF_ADF_CYLINDER_BYTES) != target->cylinder_crc)
        return REMOUNT_WRONG_DISK;
    if (target->sample_sector) {
        ULONG offset = (ULONG)target->sample_sector * ALF_ADF_SECTOR_BYTES;
        if (!read_disk(io, buffer, offset, ALF_ADF_SECTOR_BYTES))
            return REMOUNT_READ_ERROR;
        if (alf_adf_crc(buffer, ALF_ADF_SECTOR_BYTES) != target->sample_crc)
            return REMOUNT_WRONG_DISK;
    }
    return REMOUNT_OK;
}
#endif

static enum remount_result verify_target(struct IOStdReq *io, uint8_t *buffer,
                                         const struct alf_launch_target *target)
{
    enum remount_result result = REMOUNT_READ_ERROR;
    unsigned int attempt;
    unsigned int settle_frames = target && target->folder ? 55 : 10;
    for (attempt = 0; attempt < 3; attempt++) {
        enum remount_result read;
        frames(settle_frames);
#ifdef ALF_GOTEK_GAMES
        if (target)
            read = verify_game_disk(io, buffer, target);
        else
#endif
            read = read_target_sector(io, buffer);
        if (read == REMOUNT_OK)
            return read;
        if (read == REMOUNT_WRONG_DISK)
            result = read;
    }
    return result;
}

#ifdef ALF_GOTEK_BOOT
int alf_boot_target_mounted(struct IOStdReq *boot_io)
{
    uint8_t *buffer = AllocMem(ALF_DA_SECTOR_SIZE, MEMF_CHIP);
    int matched;
    if (!buffer)
        return 0;
    matched = read_target_sector(boot_io, buffer) == REMOUNT_OK;
    stop_motor(boot_io);
    boot_io->io_Data = 0;
    FreeMem(buffer, ALF_DA_SECTOR_SIZE);
    return matched;
}
#endif
#endif

/* Hand off between OS trackdisk and raw controller ownership. A queued name
 * selection takes effect on DA exit, so verify readable media afterwards.
 * Failed switches can leave us inside a game folder: require A.L.F. to be
 * remounted before allowing another relative name-selection command. */
static enum probe_result probe_with_port(struct IOStdReq *boot_io, struct MsgPort *port,
                                          struct alf_da_status *status, enum remount_result *remount,
                                         enum swap_result *swap, const struct alf_launch_target *target,
                                         struct catalog_request *catalog)
{
    static struct IOStdReq df0;
    static struct DiscResourceUnit owner;
#ifdef ALF_GOTEK_LAUNCHER
    static int launcher_boot_known;
#endif
    uint16_t *words;
    uint8_t *boot_block;
    int booted_df0;
    enum probe_result result;

    df0.io_Message.mn_Node.ln_Type = NT_REPLYMSG;
    df0.io_Message.mn_ReplyPort = port;
    df0.io_Message.mn_Length = sizeof(df0);
    if (OpenDevice((CONST_STRPTR)"trackdisk.device", 0, (struct IORequest *)&df0, 0))
        return PROBE_BOOT_DRIVE;
    booted_df0 = df0.io_Unit == boot_io->io_Unit;
    CloseDevice((struct IORequest *)&df0);
    if (!booted_df0)
        return PROBE_BOOT_DRIVE;

    DiskBase = OpenResource((CONST_STRPTR)DISKNAME);
    if (!DiskBase)
        return PROBE_RESOURCE;
    words = AllocMem(BUFFER_BYTES, MEMF_CHIP);
    if (!words)
        return PROBE_MEMORY;

    boot_block = (uint8_t *)(words + CAPTURE_WORDS);
    if (!read_disk(boot_io, boot_block, 0, BOOT_BLOCK_BYTES)) {
        stop_motor(boot_io);
#ifdef ALF_GOTEK_LAUNCHER
        result = launcher_boot_known ? PROBE_RESTORE_LAUNCHER : PROBE_BOOT_READ;
#else
        result = PROBE_BOOT_READ;
#endif
        goto release_buffer;
    }
#ifdef ALF_GOTEK_LAUNCHER
    if (!launcher_identity_matches(boot_block)) {
        stop_motor(boot_io);
        result = launcher_boot_known ? PROBE_RESTORE_LAUNCHER : PROBE_BOOT_READ;
        goto release_buffer;
    }
    launcher_boot_known = 1;
#endif
    if (!stop_motor(boot_io)) {
        result = PROBE_MOTOR;
        goto release_buffer;
    }

    owner.dru_Message.mn_Node.ln_Type = NT_MESSAGE;
    owner.dru_Message.mn_Node.ln_Name = "A.L.F. read-only probe";
    owner.dru_Message.mn_ReplyPort = port;
    owner.dru_Message.mn_Length = sizeof(owner);
    owner.dru_Index.is_Node.ln_Type = NT_INTERRUPT;
    owner.dru_DiscBlock.is_Node.ln_Type = NT_INTERRUPT;
    owner.dru_DiscSync.is_Node.ln_Type = NT_INTERRUPT;
    while (!GetUnit(&owner)) {
        WaitPort(port);
        GetMsg(port);
    }
    result = read_status(words, status, swap, target, catalog);
    GiveUnit();
    if (result == PROBE_OK || result == PROBE_TIMEOUT || result == PROBE_NO_STATUS) {
#ifdef ALF_GOTEK_SWAP
        if (*swap != SWAP_NOT_SENT) {
            *remount = verify_target(boot_io, (uint8_t *)words, target);
#ifdef ALF_GOTEK_LAUNCHER
            if (*swap != SWAP_ACK || *remount != REMOUNT_OK) {
                if (!read_disk(boot_io, (uint8_t *)words, 0, BOOT_BLOCK_BYTES)
                    || !launcher_identity_matches((uint8_t *)words))
                    result = PROBE_RESTORE_LAUNCHER;
            }
#endif
        } else
#endif
            *remount = verify_boot_block(boot_io, (uint8_t *)words, boot_block);
        stop_motor(boot_io);
    }
#ifdef ALF_GOTEK_LAUNCHER
    if (result == PROBE_RETURN_TRACK && *swap != SWAP_NOT_SENT)
        result = PROBE_RESTORE_LAUNCHER;
#endif
release_buffer:
    boot_io->io_Data = 0;
    FreeMem(words, BUFFER_BYTES);
    return result;
}

static enum probe_result run_df0(struct IOStdReq *boot_io, struct alf_da_status *status,
                                enum remount_result *remount, enum swap_result *swap,
                                const struct alf_launch_target *target, struct catalog_request *catalog)
{
    struct MsgPort port;
    LONG bit = AllocSignal(-1);
    enum probe_result result;
    *remount = REMOUNT_NOT_RUN;
    *swap = SWAP_NOT_SENT;
    if (bit < 0)
        return PROBE_RESOURCE;
    port.mp_Node.ln_Type = NT_MSGPORT;
    port.mp_Flags = PA_SIGNAL;
    port.mp_SigBit = bit;
    port.mp_SigTask = FindTask(0);
    port.mp_MsgList.lh_Head = (struct Node *)&port.mp_MsgList.lh_Tail;
    port.mp_MsgList.lh_Tail = 0;
    port.mp_MsgList.lh_TailPred = (struct Node *)&port.mp_MsgList.lh_Head;

    result = probe_with_port(boot_io, &port, status, remount, swap, target, catalog);
    FreeSignal(bit);
    return result;
}

enum probe_result alf_probe_df0(struct IOStdReq *boot_io, struct alf_da_status *status,
                                enum remount_result *remount, enum swap_result *swap,
                                const struct alf_launch_target *target)
{
    return run_df0(boot_io, status, remount, swap, target, 0);
}

#ifdef ALF_USB_CATALOG
enum alf_catalog_read_result alf_df0_read_catalog(struct IOStdReq *boot_io, char *text,
                                                 size_t capacity, size_t *length,
                                                 const volatile ULONG *frame_counter,
                                                 struct alf_catalog_timing *timing)
{
    struct catalog_request request = {text, capacity, length, ALF_CATALOG_NOT_READ, frame_counter, timing};
    struct alf_da_status status;
    enum remount_result remount;
    enum swap_result swap;
    ULONG started = frame_counter ? *frame_counter : 0;
    enum probe_result probe;
    timing->seek_in = timing->direct_access = timing->seek_out = timing->total = 0;
    probe = run_df0(boot_io, &status, &remount, &swap, 0, &request);
    if (frame_counter)
        timing->total = *frame_counter - started;
    if (probe != PROBE_OK)
        return ALF_CATALOG_NOT_READ;
    if (remount != REMOUNT_OK)
        return ALF_CATALOG_IO;
    return request.result;
}
#endif
