/* Copper Dreams: original pixel logo, animated copper bands and a CPU scroller.
 * All allocation, text rendering and Copper merging happen in task context.
 * During synchronous disk reads, VBlank only updates pre-bound Copper values
 * and a small strip of screen memory. It does not use CIA timers or the blitter.
 */
#include <exec/memory.h>
#include <graphics/gfxbase.h>
#include <graphics/copper.h>
#include <graphics/gfxmacros.h>
#include <hardware/custom.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include "splash.h"

extern struct GfxBase *GfxBase;
static struct Custom *const custom = (struct Custom *)0xdff000;
enum { TOP = 56, LINES = 112, SCROLL_Y = 210, STRIDE = 256, STRIP_BYTES = STRIDE * 8 };
static struct Screen *display;
static struct RastPort *port;
static struct UCopList copper;
static struct UCopList *saved_copper;
static volatile UWORD *background[LINES], *foreground[LINES];
static UBYTE *strip;
static unsigned int period, scroll, frame;
static volatile UWORD active;
static const BYTE wave[64] = {
    0,3,6,9,12,15,18,20,23,25,27,28,30,31,31,32,
    32,32,31,31,30,28,27,25,23,20,18,15,12,9,6,3,
    0,-3,-6,-9,-12,-15,-18,-20,-23,-25,-27,-28,-30,-31,-31,-32,
    -32,-32,-31,-31,-30,-28,-27,-25,-23,-20,-18,-15,-12,-9,-6,-3
};
static const UWORD teal[16] = {0x001,0x012,0x023,0x034,0x045,0x056,0x067,0x078,
    0x089,0x09a,0x0ab,0x1bc,0x3cd,0x6de,0x9ef,0xcff};
static const UWORD purple[16] = {0x001,0x102,0x203,0x304,0x405,0x506,0x607,0x708,
    0x809,0x90a,0xa1b,0xb3c,0xc5d,0xd8e,0xebf,0xfdf};
static const UWORD blue[16] = {0x001,0x002,0x013,0x014,0x025,0x026,0x037,0x048,
    0x059,0x06a,0x17b,0x28c,0x49d,0x6be,0x9df,0xcef};
static const UWORD colours[8] = {0x001,0x123,0x113,0x768,0x5db,0x245,0xbdf,0x345};

static void text(int x, int y, UWORD pen, const char *message)
{
    int length = 0;
    while (message[length]) length++;
    SetAPen(port, pen);
    Move(port, x, y);
    Text(port, (CONST_STRPTR)message, length);
}

static void rect(int x, int y, int w, int h, UWORD pen)
{
    SetAPen(port, pen);
    RectFill(port, x, y, x + w - 1, y + h - 1);
}

static void draw_logo(void)
{
    static const UBYTE glyphs[3][7] = {
        {14,17,17,31,17,17,17}, {16,16,16,16,16,16,31}, {31,16,16,30,16,16,16}
    };
    /* Shadow/extrusion first, then the Copper-coloured face. No external art. */
    for (int pass = 0; pass < 2; pass++) {
        int shift = pass ? 0 : 4;
        UWORD pen = pass ? 4 : 2;
        for (int g = 0; g < 3; g++) {
            for (int y = 0; y < 7; y++) {
                for (int x = 0; x < 5; x++) {
                    if (glyphs[g][y] & (16 >> x))
                        rect(42 + g * 82 + x * 10 + shift, 77 + y * 10 + shift, 9, 9, pen);
                }
            }
            rect(101 + g * 82 + shift, 137 + shift, 9, 9, pen);
        }
    }
}

/* Bind exactly the marker moves emitted by our UCopList, never arbitrary
 * system palette writes. The OS owns the merged list and its memory. */
static int bind_copper(void)
{
    struct cprlist *list = GfxBase->ActiView->LOFCprList;
    unsigned int bg = 0, fg = 0;
    for (; list; list = list->Next) {
        UWORD *words = list->start;
        for (int i = 0; i < list->MaxCount; i++, words += 2) {
            if (words[0] == 0xffff && words[1] == 0xfffe) break;
            if (words[0] == 0x180 && words[1] == 0x123 && bg < LINES)
                background[bg++] = words + 1;
            if (words[0] == 0x188 && words[1] == 0x456 && fg < LINES)
                foreground[fg++] = words + 1;
        }
    }
    return bg == LINES && fg == LINES;
}

void alf_splash_tick(void)
{
    if (!active) return;
    unsigned int phase = (frame++ >> 1) & 63;
    int centres[3] = {28 + wave[phase] / 2,
                     55 + wave[(phase + 21) & 63], 83 + wave[(phase + 42) & 63] / 2};
    for (unsigned int y = 0; y < LINES; y++) {
        UWORD colour = 0x001;
        for (unsigned int bar = 0; bar < 3; bar++) {
            int distance = (int)y - centres[bar];
            if (distance < 0) distance = -distance;
            if (distance < 16) colour = (bar == 0 ? teal : bar == 1 ? purple : blue)[15 - distance];
        }
        *background[y] = colour;
        *foreground[y] = teal[8 + ((y + phase) & 7)];
    }
    if (strip) {
        unsigned int offset = scroll >> 3, shift = scroll & 7;
        for (unsigned int y = 0; y < 8; y++) {
            const UBYTE *source = strip + y * STRIDE + offset;
            UBYTE *one = display->BitMap.Planes[1] + (SCROLL_Y + y) * display->BitMap.BytesPerRow;
            UBYTE *two = display->BitMap.Planes[2] + (SCROLL_Y + y) * display->BitMap.BytesPerRow;
            for (unsigned int x = 0; x < 40; x++) {
                UBYTE bits = shift ? (source[x] << shift) | (source[x + 1] >> (8 - shift)) : source[x];
                one[x] = two[x] = bits;
            }
        }
        if (++scroll == period) scroll = 0;
    }
}

void alf_splash_status(const char *message)
{
    rect(0, 174, 320, 16, 0);
    int length = 0;
    while (message[length]) length++;
    text((320 - length * 6) / 2, 185, 6, message);
    WaitBlit();
}

int alf_splash_begin(struct Screen *screen, struct RastPort *rp)
{
    display = screen;
    port = rp;
    scroll = frame = 0;
    rect(0, 0, 320, 256, 0);
    LoadRGB4(&screen->ViewPort, colours, 8);
    text(100, 31, 6, "A.L.F. PRESENTS");
    text(121, 48, 3, "COPPER DREAMS");
    draw_logo();
    text(67, 161, 6, "AMIGA LAUNCHER FOR FLASHFLOPPY");
    rect(12, 200, 296, 1, 5);
    rect(12, 226, 296, 1, 5);
    text(79, 245, 3, "68000  /  COPPER  /  PURE AMIGA");
    alf_splash_status("OPENING USB");
    /* Render a repeated message once. VBlank scrolls a 320x7 window through
     * the strip with byte shifts, without calling graphics.library in IRQs. */
    static const char message[] = "   A.L.F. IS RAIDING YOUR USB...   GREETINGS TO THE AMIGA SCENE!   "
        "CODE, COPPER AND FLOPPY DREAMS...   KEEP THE AMIGA ALIVE!   ";
    unsigned int length = sizeof(message) - 1;
    period = length * rp->Font->tf_XSize;
    strip = AllocMem(STRIP_BYTES, MEMF_CHIP | MEMF_CLEAR);
    if (strip) {
        struct BitMap bitmap;
        struct RastPort text_port;
        InitBitMap(&bitmap, 1, STRIDE * 8, 8);
        bitmap.Planes[0] = strip;
        InitRastPort(&text_port);
        text_port.BitMap = &bitmap;
        SetFont(&text_port, rp->Font);
        SetAPen(&text_port, 1);
        SetDrMd(&text_port, JAM1);
        Move(&text_port, 0, rp->Font->tf_Baseline);
        Text(&text_port, (CONST_STRPTR)message, length);
        /* Only the first screen-width needs repeating for the wrap window. */
        Move(&text_port, period, rp->Font->tf_Baseline);
        Text(&text_port, (CONST_STRPTR)message, 54);
    }
    if (!UCopperListInit(&copper, LINES * 3 + 3)) return 0;
    for (unsigned int y = 0; y < LINES; y++) {
        CWAIT(&copper, TOP + y, 0);
        CMOVE(&copper, custom->color[0], 0x123);
        CMOVE(&copper, custom->color[4], 0x456);
    }
    CWAIT(&copper, TOP + LINES, 0);
    CMOVE(&copper, custom->color[0], 0x001);
    CEND(&copper);
    saved_copper = screen->ViewPort.UCopIns;
    screen->ViewPort.UCopIns = &copper;
    WaitBlit();
    RethinkDisplay();
    WaitTOF();
    if (!bind_copper()) return 0;
    active = 1;
    return 1;
}

void alf_splash_end(void)
{
    /* Disable publication before detaching/freeing any animation resources. */
    Disable();
    active = 0;
    Enable();
    if (display && display->ViewPort.UCopIns == &copper) {
        display->ViewPort.UCopIns = saved_copper;
        RethinkDisplay();
        WaitTOF();
    }
    if (copper.FirstCopList) {
        FreeCopList(copper.FirstCopList);
        copper.FirstCopList = copper.CopList = 0;
    }
    if (strip) { FreeMem(strip, STRIP_BYTES); strip = 0; }
    display = 0;
}

#ifdef ALF_UI_SMOKE
/* Export the exact Copper MOVE values for the captured raster, not a
 * host-side recreation of the animation. Emulator debugger stops at return. */
UWORD *alf_splash_capture_palette(void)
{
    static UWORD rows[256][8];
    for (unsigned int y = 0; y < 256; y++) {
        for (unsigned int pen = 0; pen < 8; pen++) rows[y][pen] = colours[pen];
        if (y >= TOP && y < TOP + LINES && active) {
            rows[y][0] = *background[y - TOP];
            rows[y][4] = *foreground[y - TOP];
        }
    }
    return active ? &rows[0][0] : 0;
}
#endif
