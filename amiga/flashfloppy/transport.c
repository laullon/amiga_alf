/* Runtime FlashFloppy transport for an Amiga booted from Gotek DF0. */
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
#include "alf_packed.h"
#include "alf_adf.h"
#include "transport.h"
#include "alf_profile.h"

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

void alf_reboot_after_mount(void)
{
    frames(60);
    alf_reboot();
}

static int track_zero(void)
{
    return !(ciaa->ciapra & CIAF_DSKTRACK0);
}

static void step_delay(void)
{
    /* Use the hardware-tested VHPOSR word read. A 68000 longword read of
     * VPOSR/VHPOSR samples the registers in separate bus cycles; combining
     * their vertical bits can miscount at a rollover and shorten a wait.
     * Count observed transitions instead: an interrupt may lengthen a wait,
     * but never advances it by unobserved lines. The first transition can
     * be partial, leaving at least 64 complete PAL or NTSC scanlines.
     * Keep the VBlank work small rather than weakening the drive timing. */
    UWORD previous = custom->vhposr & 0xff00u;
    unsigned int lines = 65;
    while (lines) {
        UWORD line = custom->vhposr & 0xff00u;
        if (line != previous) {
            previous = line;
            lines--;
        }
    }
}

static void step(void)
{
    ciab->ciaprb &= ~CIAF_DSKSTEP;
    (void)ciab->ciaprb;
    ciab->ciaprb |= CIAF_DSKSTEP;
    step_delay();
}

#ifdef ALF_UI_SMOKE
/* Verify DMA buffers also fit while the large record array and splash coexist.
 * The emulator has no Gotek, so this is a memory gate rather than a DA pass. */
int alf_smoke_catalog_memory(void)
{
    void *buffer = AllocMem(BUFFER_BYTES, MEMF_CHIP);
    if (!buffer) return 0;
    FreeMem(buffer, BUFFER_BYTES);
    return 1;
}
/* Emulator performance checks use the real wait without pulsing drive pins. */
void alf_smoke_seek_pacing(void)
{
    for (unsigned int i = 0; i < DA_CYLINDER; i++) step_delay();
}
uint32_t alf_smoke_cylinder_crc(void)
{
    static uint8_t bytes[ALF_ADF_CYLINDER_BYTES];
    return alf_adf_crc(bytes, sizeof(bytes));
}
#endif

static int wait_disk_dma(void)
{
    unsigned int frame;
    for (frame = 0; frame < DMA_TIMEOUT_FRAMES; frame++) {
        if (custom->intreqr & INTF_DSKBLK)
            break;
        WaitTOF();
    }
    custom->dsklen = DSKDMAOFF;
    if (frame == DMA_TIMEOUT_FRAMES) alf_metrics.count[ALF_C_DMA_TIMEOUT]++;
    return frame < DMA_TIMEOUT_FRAMES;
}

static int capture(uint16_t *words, int data)
{
    unsigned int parent = alf_profile_enter(data ? ALF_P_DATA_DMA : ALF_P_STATUS_DMA);
    int result;
    alf_metrics.count[data ? ALF_C_DATA_CAPTURE : ALF_C_STATUS_CAPTURE]++;
    const UWORD length = 0x8000u | CAPTURE_WORDS; /* DMA enabled, write bit clear. */
    custom->adkcon = DISK_CONTROL;
    custom->adkcon = ADKF_SETCLR | ADKF_FAST | ADKF_WORDSYNC;
    custom->dsksync = 0x4489;
    custom->intreq = DISK_IRQS;
    custom->dskpt = words;
    custom->dsklen = length;
    custom->dsklen = length;
    result = wait_disk_dma();
    alf_profile_leave(parent);
    return result;
}

static int decode_status(const uint16_t *words, struct alf_da_status *reply)
{
    unsigned int parent = alf_profile_enter(ALF_P_STATUS_DECODE);
    int result = alf_mfm_status(words, CAPTURE_WORDS, reply);
    if (result) alf_metrics.count[ALF_C_DECODE_FAIL]++;
    alf_profile_leave(parent);
    return result;
}

/* Commands are sent only to virtual sector zero after a valid status reply. */
static enum swap_result send_command(uint16_t *words, const uint8_t *payload, uint8_t command_count,
                                     struct alf_da_status *reply)
{
    const UWORD length = 0xc000u | ALF_MFM_COMMAND_WORDS;
    unsigned int attempt, parent = alf_profile_enter(ALF_P_ENCODE);
    int encoded = alf_mfm_command(words, CAPTURE_WORDS, payload);
    alf_profile_leave(parent);
    if (encoded) return SWAP_NOT_SENT;
    alf_metrics.count[ALF_C_COMMANDS]++;
    parent = alf_profile_enter(ALF_P_WRITE_DMA);

    custom->intreq = DISK_IRQS;
    custom->adkcon = DISK_CONTROL;
    custom->adkcon = ADKF_SETCLR | ADKF_FAST | ADKF_MFMPREC;
    custom->dskpt = words;
    custom->dsklen = length;
    custom->dsklen = length;
    int completed = wait_disk_dma();
    alf_profile_leave(parent);
    if (!completed) return SWAP_DMA_TIMEOUT;

    parent = alf_profile_enter(ALF_P_ACK_WAIT);
    frames(2);
    alf_profile_leave(parent);
    for (attempt = 0; attempt < 2; attempt++) {
        if (attempt) alf_metrics.count[ALF_C_ACK_RETRY]++;
        if (capture(words, 0) && decode_status(words, reply) == 0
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

struct catalog_request;
struct catalog_request {
    struct alf_packed_stream *stream;
    enum alf_catalog_read_result result;
    void (*on_reading)(void);
    void (*on_progress)(unsigned int,unsigned int);
    const struct alf_cache_descriptor *candidates;
    unsigned int header_seen;
    int cached_slot;
    uint8_t id[ALF_CACHE_ID_BYTES];
};
/* FAT provides the first file sector before any cluster traversal. A matching
 * host ID accepts that prefix and stops the SAME DA request successfully. */
static int catalog_consume(void *context, const uint8_t *bytes, size_t length)
{
    struct catalog_request *request=context;
    if (!request->header_seen) {
        if (alf_packed_identify(bytes,length,request->id)) return -1;
        request->header_seen=1;
        request->cached_slot=alf_cache_match(request->candidates,request->id);
        if (request->cached_slot>=0) return 1;
        if (request->on_reading) request->on_reading();
    }
    int result=alf_packed_feed(request->stream,bytes,length);
    if(!result && request->on_progress)
        request->on_progress((unsigned int)request->stream->parser->count,0);
    return result;
}

struct da_window {
    uint16_t *words;
    uint32_t base;
    uint8_t command_count;
    int cached;
    size_t cursor; /* valid only until words are overwritten */
};

static int decode_sector(struct da_window *window, uint8_t index, uint8_t *sector)
{
    unsigned int parent = alf_profile_enter(ALF_P_DATA_DECODE);
    int result = alf_mfm_sector_next(window->words, CAPTURE_WORDS, index, sector, &window->cursor);
    if (result) alf_metrics.count[ALF_C_DECODE_FAIL]++;
    alf_profile_leave(parent);
    return result;
}

/* SET_LBA maps eight USB sectors into DA sectors 1..8; sector 0 remains
 * the command/status channel. Cached captures are valid only for this base. */
static int read_usb_sector(void *context, uint32_t lba, uint8_t *sector)
{
    struct da_window *window = context;
    uint32_t base = lba & ~UINT32_C(7);
    uint8_t index = (uint8_t)(lba - base + 1);
    unsigned int attempt;
    alf_profile_request(lba);

    if (!window->cached || base != window->base) {
        uint8_t command[ALF_DA_SECTOR_SIZE];
        struct alf_da_status reply;
        alf_metrics.count[ALF_C_CACHE_MISS]++;
        alf_metrics.count[ALF_C_SET_LBA]++;
        window->cached = 0;
        window->cursor = 0; /* command encoding destroys the capture */
        if (alf_da_encode(command, sizeof(command), ALF_DA_SET_LBA, base)
            || send_command(window->words, command, window->command_count, &reply) != SWAP_ACK
            || reply.lba != base || reply.data_sectors != 8)
            return -1;
        window->command_count = reply.command_count;
        window->base = base;
        /* Read a fresh revolution after the firmware has acknowledged the LBA. */
    } else if (decode_sector(window, index, sector) == 0) {
        alf_metrics.count[ALF_C_CACHE_HIT]++;
        return 0;
    } else {
        alf_metrics.count[ALF_C_CACHE_MISS]++;
    }

    for (attempt = 0; attempt < 2; attempt++) {
        window->cursor = 0; /* every DMA replaces all raw words */
        window->cached = 0;
        if (capture(window->words, 1) && decode_sector(window, index, sector) == 0) {
            window->cached = 1;
            return 0;
        }
    }
    return -1;
}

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

    custom->intena = DISK_IRQS;
    custom->dmacon = DMAF_SETCLR | DMAF_DISK;
    custom->dsklen = DSKDMAOFF;
    ciab->ciaprb = idle;
    ciab->ciaprb = (idle | CIAF_DSKSIDE) & ~CIAF_DSKMOTOR;
    ciab->ciaprb &= ~CIAF_DSKSEL0;  /* latch motor on, select side 0 */
    unsigned int parent = alf_profile_enter(ALF_P_MOTOR);
    frames(32);
    alf_profile_leave(parent);
    if (track_zero()) {
        parent = alf_profile_enter(ALF_P_SEEK_OUT);
        ciab->ciaprb &= ~CIAF_DSKDIREC;
        WaitTOF();
        for (cylinder = 0; cylinder < DA_CYLINDER; cylinder++) {
            step();
            alf_metrics.count[ALF_C_STEPS_OUT]++;
        }
        frames(2);
        alf_profile_leave(parent);

        result = PROBE_TIMEOUT;
        for (attempt = 0; attempt < 2; attempt++) {
            if (capture(words, 0)) {
                if (decode_status(words, status) == 0) {
                    result = PROBE_OK;
                    if (catalog) {
                        struct da_window window = {words, 0, status->command_count, 0, 0};
                        catalog->result = alf_catalog_read_stream(read_usb_sector, &window, ALF_CATALOG_FAT_NAME,
                            ALF_PACK_FILE_BYTES, catalog_consume, catalog);
                        break;
                    }
                    const char *name = target->folder ? target->folder : target->name;
                    *swap = select_target(words, status->command_count, name);
                    break;
                }
                result = PROBE_NO_STATUS;
            }
        }

        parent = alf_profile_enter(ALF_P_SEEK_BACK);
        ciab->ciaprb |= CIAF_DSKDIREC;
        frames(2);
        for (cylinder = 0; cylinder < DA_CYLINDER && !track_zero(); cylinder++) {
            step();
            alf_metrics.count[ALF_C_STEPS_BACK]++;
        }
        if (!track_zero())
            result = PROBE_RETURN_TRACK;
        frames(2);
        alf_profile_leave(parent);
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

static enum remount_result verify_boot_block(struct IOStdReq *io, uint8_t *actual,
                                               const uint8_t *expected)
{
    if (!read_disk(io, actual, 0, BOOT_BLOCK_BYTES))
        return REMOUNT_READ_ERROR;
    return same_boot_block(actual, expected) ? REMOUNT_OK : REMOUNT_WRONG_DISK;
}

/* Some game disks share cylinder zero. The catalog supplies an additional
 * sector chosen to distinguish disk one from the other declared disks. */
static enum remount_result verify_game_disk(struct IOStdReq *io, uint8_t *buffer,
                                              const struct alf_launch_target *target)
{
    if (!read_disk(io, buffer, 0, ALF_ADF_CYLINDER_BYTES))
        return REMOUNT_READ_ERROR;
    if (alf_adf_crc(buffer, ALF_ADF_CYLINDER_BYTES) != target->cylinder_crc)
        return REMOUNT_WRONG_DISK;
    /* Every accepted catalog record carries this second fingerprint. */
    ULONG offset = (ULONG)target->sample_sector * ALF_ADF_SECTOR_BYTES;
    if (!read_disk(io, buffer, offset, ALF_ADF_SECTOR_BYTES))
        return REMOUNT_READ_ERROR;
    if (alf_adf_crc(buffer, ALF_ADF_SECTOR_BYTES) != target->sample_crc)
        return REMOUNT_WRONG_DISK;
    return REMOUNT_OK;
}

static enum remount_result verify_target(struct IOStdReq *io, uint8_t *buffer,
                                         const struct alf_launch_target *target)
{
    enum remount_result result = REMOUNT_READ_ERROR;
    unsigned int attempt;
    unsigned int settle_frames = target && target->folder ? 55 : 10;
    for (attempt = 0; attempt < 3; attempt++) {
        enum remount_result read;
        frames(settle_frames);
        read = verify_game_disk(io, buffer, target);
        if (read == REMOUNT_OK)
            return read;
        if (read == REMOUNT_WRONG_DISK)
            result = read;
    }
    return result;
}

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
    static int launcher_boot_known;
    uint16_t *words;
    uint8_t *boot_block;
    int booted_df0;
    unsigned int parent;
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

    parent = alf_profile_enter(ALF_P_BOOT_READ);
    boot_block = (uint8_t *)(words + CAPTURE_WORDS);
    if (!read_disk(boot_io, boot_block, 0, BOOT_BLOCK_BYTES)) {
        stop_motor(boot_io);
        result = launcher_boot_known ? PROBE_RESTORE_LAUNCHER : PROBE_BOOT_READ;
        goto release_buffer;
    }
    if (!launcher_identity_matches(boot_block)) {
        stop_motor(boot_io);
        result = launcher_boot_known ? PROBE_RESTORE_LAUNCHER : PROBE_BOOT_READ;
        goto release_buffer;
    }
    launcher_boot_known = 1;
    if (!stop_motor(boot_io)) {
        result = PROBE_MOTOR;
        goto release_buffer;
    }

    alf_profile_leave(parent);
    parent = alf_profile_enter(ALF_P_OWNER);
    owner.dru_Message.mn_Node.ln_Type = NT_MESSAGE;
    owner.dru_Message.mn_Node.ln_Name = "A.L.F. disk transport";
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
    alf_profile_leave(parent);
    parent = alf_profile_enter(ALF_P_RESTORE);
    if (result == PROBE_OK || result == PROBE_TIMEOUT || result == PROBE_NO_STATUS) {
        if (*swap != SWAP_NOT_SENT) {
            *remount = verify_target(boot_io, (uint8_t *)words, target);
            if (*swap != SWAP_ACK || *remount != REMOUNT_OK) {
                if (!read_disk(boot_io, (uint8_t *)words, 0, BOOT_BLOCK_BYTES)
                    || !launcher_identity_matches((uint8_t *)words))
                    result = PROBE_RESTORE_LAUNCHER;
            }
        } else
            *remount = verify_boot_block(boot_io, (uint8_t *)words, boot_block);
        stop_motor(boot_io);
    }
    if (result == PROBE_RETURN_TRACK && *swap != SWAP_NOT_SENT)
        result = PROBE_RESTORE_LAUNCHER;
release_buffer:
    alf_profile_leave(parent);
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

static enum alf_catalog_read_result read_catalog_source(struct IOStdReq *boot_io,
    struct alf_catalog_parser *parser, void (*on_reading)(void),
    void (*on_progress)(unsigned int,unsigned int),
    const struct alf_cache_descriptor *candidates, uint8_t *id, int *slot)
{
    struct alf_packed_stream *stream = AllocMem(sizeof(*stream), MEMF_PUBLIC);
    if (!stream) return ALF_CATALOG_MEMORY;
    alf_packed_begin(stream, parser);
    struct catalog_request request;
    request.stream=stream;request.result=ALF_CATALOG_NOT_READ;request.on_reading=on_reading;
    request.on_progress=on_progress;
    request.candidates=candidates;request.header_seen=0;request.cached_slot=-1;
    struct alf_da_status status;
    enum remount_result remount;
    enum swap_result swap;
    enum probe_result probe;
    probe = run_df0(boot_io, &status, &remount, &swap, 0, &request);
    enum alf_catalog_read_result result = request.result;
    if (probe != PROBE_OK) result = ALF_CATALOG_NOT_READ;
    else if (remount != REMOUNT_OK) result = ALF_CATALOG_IO;
    else if (result == ALF_CATALOG_READ) {
        if (request.cached_slot>=0) result=ALF_CATALOG_CACHED;
        else if (alf_packed_finish(stream)) result=ALF_CATALOG_INVALID;
        if (result==ALF_CATALOG_READ || result==ALF_CATALOG_CACHED) {
            if (id) for (unsigned int i=0;i<ALF_CACHE_ID_BYTES;i++) id[i]=request.id[i];
            if (slot) *slot=request.cached_slot;
        }
    }
    FreeMem(stream, sizeof(*stream));
    return result;
}

enum alf_catalog_read_result alf_df0_read_catalog(struct IOStdReq *boot_io,
    struct alf_catalog_parser *parser, void (*on_reading)(void))
{
    return read_catalog_source(boot_io,parser,on_reading,0,0,0,0);
}
enum alf_catalog_read_result alf_df0_catalog_source(void *context,
    const struct alf_cache_descriptor *candidates, struct alf_catalog_game *games, size_t capacity,
    size_t *count, uint8_t id[ALF_CACHE_ID_BYTES], int *slot)
{
    struct alf_catalog_source_context *source=context;
    struct alf_catalog_parser parser;
    alf_catalog_begin(&parser,games,capacity);
    enum alf_catalog_read_result result=read_catalog_source(source->boot_io,&parser,
        source->on_reading,source->on_progress,candidates,id,slot);
    if (result==ALF_CATALOG_READ) {
        int parsed=alf_catalog_finish(&parser);
        if (parsed<0) return ALF_CATALOG_INVALID;
        *count=(size_t)parsed;
        if(source->on_progress)source->on_progress((unsigned int)parsed,(unsigned int)parsed);
    }
    return result;
}
