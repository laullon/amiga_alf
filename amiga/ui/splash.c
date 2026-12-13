/* Afterglow. The loading scene and library header share one Copper list.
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
#include "alf_packed.h"

extern struct GfxBase *GfxBase;
static struct Custom *const custom = (struct Custom *)0xdff000;
enum { TOP = 4, LINES = 156, SCROLL_Y = 231, STRIDE = 256, STRIP_BYTES = STRIDE * 8 };
static struct Screen *display;
static struct RastPort *port;
static struct UCopList copper;
static struct UCopList *saved_copper;
static volatile UWORD *background[LINES], *foreground[LINES];
static UBYTE *strip, *shifted_strip;
/* The same gradient slides a few lines up and down. Its 16 guard entries
 * cover the signed wave, so no frame-sized tables or per-line divisions. */
static UWORD gradient[LINES + 16];
enum { SHIFT_BYTES = 8 * STRIP_BYTES };
static unsigned int period, scroll, frame, last_games, last_total;
enum { STOPPED, LOADING, BROWSING };
enum { BANNER_LINES = ALF_BANNER_HEIGHT - TOP - 2, STARS = 5, STAR_HEIGHT = 8 };
static volatile UWORD active;
static struct Screen *owner;
static volatile UWORD *starlight[STARS];
static const BYTE wave[64] = {
    0,3,6,9,12,15,18,20,23,25,27,28,30,31,31,32,
    32,32,31,31,30,28,27,25,23,20,18,15,12,9,6,3,
    0,-3,-6,-9,-12,-15,-18,-20,-23,-25,-27,-28,-30,-31,-31,-32,
    -32,-32,-31,-31,-30,-28,-27,-25,-23,-20,-18,-15,-12,-9,-6,-3
};
/* Two per-scanline colours give the sky a slow tide and a golden reflection.
 * A static eight-colour image still works without a Copper list. */
static const UWORD sky[16] = {
    0x102,0x103,0x204,0x214,0x315,0x416,0x517,0x627,
    0x728,0x838,0xa38,0xc48,0xe58,0xf78,0xf99,0xfab
};
static const UWORD sun[16] = {
    0xffc,0xffa,0xff9,0xfe8,0xfd7,0xfc6,0xfb6,0xfa6,
    0xf96,0xf86,0xf76,0xf67,0xf58,0xf49,0xf4a,0xf5b
};
static const UWORD colours[8] = {
#include "palette.inc"
};

struct landscape {
    UWORD height;
    const UBYTE *plane[3];
    UWORD size[3];
};
#include "alf_scenery.inc"

/* Direct planar writes run only during a full scene change. Finish earlier
 * blits first, and never write across a row of an unexpected screen layout. */
static void scenery(struct BitMap *bitmap, const struct landscape *art)
{
    if (bitmap->Depth != 3 || bitmap->BytesPerRow != 40 || bitmap->Rows < art->height)
        return;
    WaitBlit();
    for (unsigned int i = 0; i < 3; i++)
        alf_lz4_decode(art->plane[i], art->size[i], bitmap->Planes[i], art->height * 40u);
}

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

/* Bind exactly the marker moves emitted by our UCopList, never arbitrary
 * system palette writes. The OS owns the merged list and its memory. */
static int bind_copper(unsigned int lines)
{
    struct cprlist *list = GfxBase->ActiView->LOFCprList;
    unsigned int bg = 0, fg = 0, twinkle = 0, restored = 0;
    for (; list; list = list->Next) {
        UWORD *words = list->start;
        for (int i = 0; i < list->MaxCount; i++, words += 2) {
            if (words[0] == 0xffff && words[1] == 0xfffe) break;
            if (words[0] == 0x182 && words[1] == 0x123 && bg < lines)
                background[bg++] = words + 1;
            if (words[0] == 0x18e && words[1] == 0x456 && fg < lines)
                foreground[fg++] = words + 1;
            if (words[0] == 0x186 && words[1] == 0x789 && twinkle < STARS)
                starlight[twinkle++] = words + 1;
            /* Reject a truncated list even if all the animated moves fit. */
            if (twinkle == STARS && words[0] == 0x186 && words[1] == colours[3]) restored |= 1;
            if (bg == lines && words[0] == 0x182 && words[1] == colours[1]) restored |= 2;
            if (fg == lines && words[0] == 0x18e && words[1] == colours[7]) restored |= 4;
        }
    }
    return bg == lines && fg == lines && twinkle == STARS && restored == 7;
}

/* Stop VBlank writes before any OS call can replace the merged list.
 * Leave a plain eight-colour image when memory or binding is unavailable. */
static void detach_copper(void)
{
    Disable();
    active = STOPPED;
    Enable();
    if (owner && owner->ViewPort.UCopIns == &copper) {
        owner->ViewPort.UCopIns = saved_copper;
        RethinkDisplay();
        WaitTOF();
    }
    owner = 0;
    if (copper.FirstCopList) {
        FreeCopList(copper.FirstCopList);
        copper.FirstCopList = copper.CopList = 0;
    }
}
static int attach_copper(struct Screen *screen, unsigned int lines)
{
    if (!UCopperListInit(&copper, lines * 3 + STARS + 5)) return 0;
    for (unsigned int y = 0; y < lines; y++) {
        CWAIT(&copper, TOP + y, 0);
        CMOVE(&copper, custom->color[1], 0x123);
        CMOVE(&copper, custom->color[7], 0x456);
        if (y < STARS * STAR_HEIGHT && y % STAR_HEIGHT == 0) {
            CMOVE(&copper, custom->color[3], 0x789);
        }
        if (y == STARS * STAR_HEIGHT) {
            CMOVE(&copper, custom->color[3], colours[3]);
        }
    }
    /* Restore all borrowed pens before the tabs or splash feedback. */
    CWAIT(&copper, TOP + lines, 0);
    CMOVE(&copper, custom->color[1], colours[1]);
    CMOVE(&copper, custom->color[7], colours[7]);
    CEND(&copper);
    owner = screen;
    saved_copper = screen->ViewPort.UCopIns;
    screen->ViewPort.UCopIns = &copper;
    WaitBlit();
    RethinkDisplay();
    WaitTOF();
    if (bind_copper(lines)) return 1;
    detach_copper();
    return 0;
}

/* Only the Copper colour words move while browsing. The backdrop, logo,
 * game rows and favourite stars all stay in their original bitplanes. */
static void twinkle_stars(unsigned int phase)
{
    static const UWORD blink[32] = {
        0x536,0x646,0x757,0x96a,0xb9e,0xcef,0xfff,0xfff,
        0xcff,0xadf,0x9ae,0x88c,0x779,0x557,0x435,0x324,
        0x324,0x435,0x536,0x658,0x87a,0x98b,0x99c,0x99c,
        0x88b,0x77a,0x669,0x557,0x435,0x324,0x324,0x435
    };
    for (unsigned int i = 0; i < STARS; i++)
        *starlight[i] = blink[((phase >> 1) + i * 13) & 31];
}
static void banner_tick(unsigned int phase)
{
    twinkle_stars(phase);
    /* Each ripple travels towards the viewer. The reflected light is
     * independent of the stationary sun and the gold stars below the art. */
    for (unsigned int y = BANNER_HORIZON - TOP; y < BANNER_LINES; y++)
        *foreground[y] = sun[(y * 3 - phase) & 15];
    /* No need to rewrite the sky until the wave has shifted by a line. */
    int shift = wave[phase] / 8;
    if (phase && shift == wave[phase-1] / 8) return;
    const UWORD *band = gradient + 8 + shift;
    for (unsigned int y = 0; y < BANNER_HORIZON - TOP; y++)
        *background[y] = band[y];
}
void alf_draw_banner(struct Screen *screen)
{
    scenery(&screen->BitMap, &banner);
    if (active == BROWSING) return;
    if (!attach_copper(screen, BANNER_LINES)) return;
    for (unsigned int i = 0; i < BANNER_HORIZON - TOP + 16; i++) {
        int shade = ((int)i - 8) / 4;
        gradient[i] = sky[shade < 0 ? 0 : shade > 14 ? 14 : shade];
    }
    for (unsigned int y = 0; y < BANNER_HORIZON - TOP; y++)
        *foreground[y] = sun[y >> 2];
    for (unsigned int y = BANNER_HORIZON - TOP; y < BANNER_LINES; y++)
        *background[y] = sky[3];
    banner_tick(0);
    frame = 0;
    active = BROWSING;
}
void alf_banner_end(void)
{
    if (active == BROWSING) detach_copper();
}

void alf_splash_tick(void)
{
    if (!active) return;
    unsigned int tick = frame++, phase = (tick >> 1) & 63;
    if (active == BROWSING) {
        if (!(tick & 1)) banner_tick(phase);
        return;
    }
    /* The colour phase advances at 25 Hz; avoid writing the identical
     * Copper values twice. The scroller still moves every video frame. */
    if (!(tick & 1)) {
        twinkle_stars(phase);
        const UWORD *band = gradient + 8 + wave[phase] / 4;
        for (unsigned int y = 0; y < LINES; y++) {
            *background[y] = y < 101 ? band[y] : sky[3];
            /* Glints move down the water below the horizon. */
            *foreground[y] = y < 101 ? sun[(y+4) >> 3] : sun[(y - phase) & 15];
        }
    }
    if (shifted_strip) {
        unsigned int offset = scroll >> 3, shift = scroll & 7;
        for (unsigned int y = 0; y < 8; y++) {
            const UBYTE *source = shifted_strip + shift * STRIP_BYTES + y * STRIDE + offset;
            UWORD *one = (UWORD *)(display->BitMap.Planes[1] + (SCROLL_Y + y) * display->BitMap.BytesPerRow);
            UWORD *two = (UWORD *)(display->BitMap.Planes[2] + (SCROLL_Y + y) * display->BitMap.BytesPerRow);
            /* 68000 longword moves require only even alignment. Half the
             * source windows can use ten direct longword copies per row. */
            if (!(offset & 1)) {
                const ULONG *words = (const ULONG *)source;
                ULONG *left = (ULONG *)one, *right = (ULONG *)two;
                for (unsigned int x = 0; x < 10; x++)
                    *left++ = *right++ = *words++;
            } else {
                /* Odd source windows need byte loads to avoid an address error. */
                for (unsigned int x = 0; x < 20; x++) {
                    UWORD bits = (UWORD)source[0] << 8 | source[1];
                    *one++ = *two++ = bits;
                    source += 2;
                }
            }
        }
        if (++scroll == period) scroll = 0;
    }
}

/* The small feedback strip never overlaps Copper animation or the scroller.
 * Blitter completion is task-only; the interrupt remains a CPU/Copper updater. */
static char *digits(char *at,unsigned int value)
{
    char reverse[10];unsigned int n=0;
    do { reverse[n++]=(char)('0'+value%10);value/=10; } while(value);
    while(n)*at++=reverse[--n];
    return at;
}
void alf_splash_progress(unsigned int games,unsigned int total)
{
    if(!display || (games==last_games && total==last_total))return;
    if(total && games>total)games=total;
    last_games=games;last_total=total;
    char message[48],*at=digits(message,games);
    if(total) { *at++=' ';*at++='/';*at++=' ';at=digits(at,total); }
    const char *suffix=total?" GAMES":" GAMES FOUND";
    while(*suffix)*at++=*suffix++;
    *at=0;
    rect(24, 200, 272, 13, 0);
    text((320 - (int)(at-message)*6)/2, 209, 3, message);
    rect(32, 186, 256, 7, 1);
    if (total) {
        unsigned int width = (ULONG)games * 256 / total;
        if (width) {
            rect(32, 186, width, 7, 4);
            rect(32, 186, width, 1, 6);
        }
    }
    for (unsigned int x = 46; x < 288; x += 16)
        rect(x, 186, 2, 7, 0);
    WaitBlit();
}
void alf_splash_status(const char *message)
{
    if(!display)return;
    rect(0, 162, 320, 16, 0);
    int length = 0;
    while (message[length]) length++;
    text((320 - length * 6) / 2, 173, 6, message);
    WaitBlit();
}

int alf_splash_begin(struct Screen *screen, struct RastPort *rp)
{
    alf_banner_end(); /* F9 changes scene while the library is live. */
    display = screen;
    port = rp;
    scroll = frame = 0;
    last_games=last_total=~0u;
    rect(0, 0, 320, 256, 0);
    LoadRGB4(&screen->ViewPort, colours, 8);
    scenery(&screen->BitMap, &sunset);
    rect(62, 132, 196, 15, 0);
    text(70, 142, 6, "AMIGA LAUNCHER FOR FLASHFLOPPY");
    rect(24, 222, 272, 1, 2);
    rect(24, 247, 272, 1, 2);
    alf_splash_status("CHECKING YOUR GAME CATALOG");
    alf_splash_progress(0,0);
    /* Render a repeated message once; prepare its eight bit alignments below.
     * VBlank copies an aligned 320x8 window without variable bit shifts. */
    static const char message[] = "   A.L.F.   *   AFTERGLOW   *   GREETINGS TO THE AMIGA SCENE!   "
        "   SPACE MARKS A FAVOURITE   *   AMIGA PICKS A RANDOM GAME   *   ";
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
    /* Prepare CPU work once in task context. Only the original text bitmap
     * needs Chip RAM for Text(); CPU lookup/shift tables may use other RAM. */
    if (strip) {
        WaitBlit();  /* Text() must finish writing the source before CPU reads. */
        shifted_strip = AllocMem(SHIFT_BYTES, MEMF_PUBLIC);
        if (shifted_strip) {
            unsigned int used = (period + 320 + 7) / 8 + 1;
            for (unsigned int shift = 0; shift < 8; shift++) {
                for (unsigned int y = 0; y < 8; y++) {
                    const UBYTE *source = strip + y * STRIDE;
                    UBYTE *dest = shifted_strip + shift * STRIP_BYTES + y * STRIDE;
                    for (unsigned int x = 0; x < used; x++)
                        dest[x] = (source[x] << shift) | (source[x + 1] >> (8 - shift));
                }
            }
        }
    }
    for (int i=0; i<LINES+16; i++) {
        int y = i + TOP - 8;
        int shade = y < 0 ? 0 : y / 7;
        gradient[i] = sky[shade > 15 ? 15 : shade];
    }
    if (!attach_copper(screen, LINES)) return 0;
    active = LOADING;
    return 1;
}

void alf_splash_end(void)
{
    detach_copper();
    if (strip) { FreeMem(strip, STRIP_BYTES); strip = 0; }
    if (shifted_strip) { FreeMem(shifted_strip, SHIFT_BYTES); shifted_strip = 0; }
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
        if (active && y >= TOP && y < TOP + (active == BROWSING ? BANNER_LINES : LINES)) {
            if (y < TOP + STARS * STAR_HEIGHT)
                rows[y][3] = *starlight[(y-TOP) / STAR_HEIGHT];
            rows[y][1] = *background[y - TOP];
            rows[y][7] = *foreground[y - TOP];
        }
    }
    return active ? &rows[0][0] : 0;
}
#endif
