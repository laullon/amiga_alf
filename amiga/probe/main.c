/* Standalone hardware diagnostic. No Workbench or game library required. */
#include <exec/execbase.h>
#include <graphics/gfxbase.h>
#include <intuition/screens.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include "direct_read.h"

#ifdef ALF_GOTEK_BOOT
extern void alf_reboot(void) __attribute__((noreturn));
#endif

struct ExecBase *SysBase;
struct GfxBase *GfxBase;
struct IntuitionBase *IntuitionBase;
static struct RastPort *port;
static const UWORD palette[8] = {
#include "palette.inc"
};
static struct TextAttr font = {(STRPTR)"topaz.font", 8, 0, FPF_ROMFONT};
static struct NewScreen ns = {0, 0, 320, 256, 3, 6, 0, 0,
    CUSTOMSCREEN | SCREENQUIET, &font, 0, 0, 0};
static struct NewWindow nw = {0, 0, 320, 256, 6, 0, IDCMP_RAWKEY,
    WFLG_BORDERLESS | WFLG_BACKDROP | WFLG_ACTIVATE, 0, 0, 0, 0, 0, 0, 0, 320, 256, CUSTOMSCREEN};

static void line(int x, int y, int pen, const char *text)
{
    UWORD length = 0;
    while (text[length])
        length++;
    SetAPen(port, pen);
    Move(port, x, y);
    Text(port, (CONST_STRPTR)text, length);
}

static void number(int x, int y, uint16_t value)
{
    char digits[6];
    char *start = digits + sizeof(digits) - 1;
    *start = 0;
    do {
        *--start = '0' + value % 10;
        value /= 10;
    } while (value);
    line(x, y, 6, start);
}

static void result_screen(enum probe_result result, const struct alf_da_status *status,
                          enum remount_result remount, enum swap_result swap)
{
    static const char *const messages[] = {
        "PASS: Direct Access replied",
        "STOP: Boot this disk from DF0",
        "STOP: Disk resource unavailable",
        "STOP: Not enough chip memory",
        "STOP: Could not stop DF0 motor",
        "STOP: DF0 did not start at track 0",
        "FAIL: Disk read timed out",
        "FAIL: No Direct Access status",
        "FAIL: DF0 did not return to track 0",
        "STOP: Could not read boot block"
    };
    static const char *const remount_messages[] = {
        "", "PASS: Boot disk readable again", "FAIL: Boot disk reread failed",
        "FAIL: Boot disk contents changed"
    };
    line(8, 118, result == PROBE_OK ? 4 : 7, messages[result]);
    if (result == PROBE_OK) {
        char firmware[sizeof(status->firmware)];
        unsigned int i;
        for (i = 0; i + 1 < sizeof(firmware) && status->firmware[i]; i++) {
            unsigned char code = status->firmware[i];
            firmware[i] = code >= 32 && code <= 126 ? code : '?';
        }
        firmware[i] = 0;
        line(8, 141, 6, "Firmware");
        line(120, 141, 6, firmware[0] ? firmware : "(blank)");
        line(8, 157, 6, "Current slot");
        number(120, 157, status->selected_slot);
        line(8, 173, 6, "Data sectors");
        number(120, 173, status->data_sectors);
    }
#ifdef ALF_GOTEK_SWAP
    if (swap != SWAP_NOT_SENT) {
        static const char *const command_messages[] = {
            "", "Command DMA timed out", "Command reply missing",
            "Command rejected", "Command accepted"
        };
        static const char *const mount_messages[] = {
            "Mount check skipped", "PASS: " ALF_SWAP_TARGET " mounted",
            "FAIL: Could not read target", "FAIL: Target sector did not match"
        };
        line(8, 189, swap == SWAP_ACK ? 6 : 7, command_messages[swap]);
        line(8, 207, remount == REMOUNT_OK ? 4 : 7, mount_messages[remount]);
    } else {
        line(8, 189, 7, "No selection command sent");
        if (remount != REMOUNT_NOT_RUN)
            line(8, 207, remount == REMOUNT_OK ? 4 : 7, remount_messages[remount]);
    }
#else
    (void)swap;
    if (remount != REMOUNT_NOT_RUN)
        line(8, 199, remount == REMOUNT_OK ? 4 : 7, remount_messages[remount]);
#endif
#ifdef ALF_GOTEK_BOOT
    if (remount == REMOUNT_OK && swap != SWAP_NOT_SENT)
        line(8, 234, 4, "Rebooting into " ALF_SWAP_TARGET);
    else
        line(8, 234, 3, "Check the Gotek before resetting.");
#elif defined(ALF_GOTEK_SWAP)
    line(8, 234, 3, "Reselect the boot ADF before reset.");
#else
    line(8, 224, 3, "Reset the Amiga to test again.");
#endif
}

#ifdef ALF_UI_SMOKE
static void checkpoint(ULONG code)
{
    extern void alf_smoke_break(struct BitMap *bitmap, ULONG value);
    WaitBlit();
    WaitTOF();
    alf_smoke_break(port->BitMap, code);
}
#endif

void ui_main(struct IOStdReq *boot_io)
{
    struct Window *window;
    struct IntuiMessage *msg;
    struct alf_da_status status;
    enum probe_result result;
    enum remount_result remount;
    enum swap_result swap;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 0);
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 0);
    if (!IntuitionBase || !GfxBase)
        return;
    nw.Screen = OpenScreen(&ns);
    if (!nw.Screen)
        return;
    window = OpenWindow(&nw);
    if (!window)
        return;
    port = window->RPort;
    LoadRGB4(&nw.Screen->ViewPort, palette, 8);
    SetDrMd(port, JAM1);
    SetAPen(port, 0);
    RectFill(port, 0, 0, 319, 255);
#ifdef ALF_GOTEK_BOOT
    if (alf_boot_target_mounted(boot_io)) {
        line(8, 24, 4, "A.L.F. / BOOT TARGET");
        line(8, 85, 4, "PASS: Booted " ALF_SWAP_TARGET);
        line(8, 110, 6, "Reselect the launcher on the Gotek.");
#ifdef ALF_UI_SMOKE
        /* The emulator can exercise the actual reset with this ADF mounted.
         * The debugger stops after the second boot, before another reset. */
        checkpoint(0xb007);
        alf_reboot();
#else
        goto idle;
#endif
    }
    line(8, 24, 4, "A.L.F. / GOTEK BOOT TEST");
    line(8, 45, 6, "Target: " ALF_SWAP_TARGET);
    line(8, 69, 7, "Put both test ADFs in the USB root.");
    line(8, 86, 6, "Press Enter to switch and reboot.");
#elif defined(ALF_GOTEK_SWAP)
    line(8, 24, 4, "A.L.F. / GOTEK SWAP TEST");
    line(8, 45, 6, "Target: " ALF_SWAP_TARGET);
    line(8, 69, 7, "Put both test ADFs in the USB root.");
    line(8, 86, 6, "Press Enter to switch DF0.");
#else
    line(8, 24, 4, "A.L.F. / GOTEK TEST");
    line(8, 45, 6, "FlashFloppy Direct Access");
    line(8, 69, 7, "Use only with a Gotek in DF0.");
    line(8, 86, 6, "Press Enter to test (~12 sec).");
#endif

#ifdef ALF_UI_SMOKE
    checkpoint(0);
#else
    for (;;) {
        int start = 0;
        WaitPort(window->UserPort);
        while ((msg = (struct IntuiMessage *)GetMsg(window->UserPort))) {
            if (msg->Code == 0x44 || msg->Code == 0x43)
                start = 1;
            ReplyMsg((struct Message *)msg);
        }
        if (start)
            break;
    }
#endif
    SetAPen(port, 0);
    RectFill(port, 0, 58, 319, 255);
    line(8, 85, 6, "Reading status. Please wait...");
    WaitBlit();
    result = alf_probe_df0(boot_io, &status, &remount, &swap);
    SetAPen(port, 0);
    RectFill(port, 0, 58, 319, 255);
    result_screen(result, &status, remount, swap);
#ifdef ALF_UI_SMOKE
    (void)msg;
    checkpoint((ULONG)swap << 16 | (ULONG)remount << 8 | (ULONG)result);
#endif
#ifdef ALF_GOTEK_BOOT
    if (remount == REMOUNT_OK && swap != SWAP_NOT_SENT) {
        unsigned int frame;
        for (frame = 0; frame < 60; frame++)
            WaitTOF();
        alf_reboot();
    }
#ifndef ALF_UI_SMOKE
idle:
#endif
#endif
    for (;;) {
        WaitPort(window->UserPort);
        while ((msg = (struct IntuiMessage *)GetMsg(window->UserPort)))
            ReplyMsg((struct Message *)msg);
    }
}
