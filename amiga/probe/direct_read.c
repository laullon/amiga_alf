/* Read-only DA transport for an Amiga booted from a Gotek in DF0. */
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
#include "direct_read.h"

struct DiskResource *DiskBase;
static volatile struct Custom *const custom = (volatile struct Custom *)0xdff000;
static volatile struct CIA *const ciaa = (volatile struct CIA *)0xbfe001;
static volatile struct CIA *const ciab = (volatile struct CIA *)0xbfd000;

enum {
    DA_CYLINDER = 255,
    CAPTURE_WORDS = 8192,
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

static int track_zero(void)
{
    return !(ciaa->ciapra & CIAF_DSKTRACK0);
}

static void step(void)
{
    ciab->ciaprb &= ~CIAF_DSKSTEP;
    (void)ciab->ciaprb;  /* hold STEP low across CIA bus cycles */
    ciab->ciaprb |= CIAF_DSKSTEP;
    WaitTOF();
}

static int capture(uint16_t *words)
{
    unsigned int frame;
    const UWORD length = 0x8000u | CAPTURE_WORDS; /* DMA enabled, write bit clear. */
    custom->intreq = DISK_IRQS;
    custom->dskpt = words;
    custom->dsklen = length;
    custom->dsklen = length;
    for (frame = 0; frame < DMA_TIMEOUT_FRAMES; frame++) {
        if (custom->intreqr & INTF_DSKBLK)
            break;
        WaitTOF();
    }
    custom->dsklen = DSKDMAOFF;
    return frame < DMA_TIMEOUT_FRAMES;
}

static enum probe_result read_status(uint16_t *words, struct alf_da_status *status)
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
    frames(32);
    if (track_zero()) {
        ciab->ciaprb &= ~CIAF_DSKDIREC;
        WaitTOF();
        for (cylinder = 0; cylinder < DA_CYLINDER; cylinder++)
            step();
        frames(2);

        custom->adkcon = DISK_CONTROL;
        custom->adkcon = ADKF_SETCLR | ADKF_FAST | ADKF_WORDSYNC;
        custom->dsksync = 0x4489;
        result = PROBE_TIMEOUT;
        for (attempt = 0; attempt < 2; attempt++) {
            if (capture(words)) {
                if (alf_mfm_status(words, CAPTURE_WORDS, status) == 0) {
                    result = PROBE_OK;
                    break;
                }
                result = PROBE_NO_STATUS;
            }
        }

        ciab->ciaprb |= CIAF_DSKDIREC;
        frames(2);
        for (cylinder = 0; cylinder < DA_CYLINDER && !track_zero(); cylinder++)
            step();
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

static enum probe_result probe_with_port(struct IOStdReq *boot_io, struct MsgPort *port,
                                          struct alf_da_status *status)
{
    static struct IOStdReq df0;
    static struct DiscResourceUnit owner;
    uint16_t *words;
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
    words = AllocMem(CAPTURE_WORDS * sizeof(*words), MEMF_CHIP);
    if (!words)
        return PROBE_MEMORY;

    boot_io->io_Command = TD_MOTOR;
    boot_io->io_Length = 0;
    if (DoIO((struct IORequest *)boot_io)) {
        FreeMem(words, CAPTURE_WORDS * sizeof(*words));
        return PROBE_MOTOR;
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
    result = read_status(words, status);
    GiveUnit();
    FreeMem(words, CAPTURE_WORDS * sizeof(*words));
    return result;
}

enum probe_result alf_probe_df0(struct IOStdReq *boot_io, struct alf_da_status *status)
{
    struct MsgPort port;
    LONG bit = AllocSignal(-1);
    enum probe_result result;
    if (bit < 0)
        return PROBE_RESOURCE;
    port.mp_Node.ln_Type = NT_MSGPORT;
    port.mp_Flags = PA_SIGNAL;
    port.mp_SigBit = bit;
    port.mp_SigTask = FindTask(0);
    port.mp_MsgList.lh_Head = (struct Node *)&port.mp_MsgList.lh_Tail;
    port.mp_MsgList.lh_Tail = 0;
    port.mp_MsgList.lh_TailPred = (struct Node *)&port.mp_MsgList.lh_Head;

    result = probe_with_port(boot_io, &port, status);
    FreeSignal(bit);
    return result;
}
