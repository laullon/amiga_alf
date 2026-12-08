/* Native, no-Workbench UI spike. Uses V34-era Intuition/graphics calls. */
#include <exec/types.h>
#include <exec/execbase.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfxbase.h>
#include <graphics/text.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include "model.h"

struct ExecBase *SysBase;
struct GfxBase *GfxBase;
struct IntuitionBase *IntuitionBase;
static struct Screen *screen;
static struct Window *window;
static struct RastPort *rp;
static struct alf_ui ui;
static const UWORD palette[16] = {
    0x112, 0x223, 0x345, 0x789, 0x5dc, 0x9fe, 0xeee, 0xfbd,
    0x435, 0x857, 0xc79, 0x235, 0x468, 0x78a, 0xfc8, 0x000
};
static struct TextAttr font = {(STRPTR)"topaz.font", 8, 0, FPF_ROMFONT};
static struct NewScreen ns = {0, 0, 320, 256, 4, 6, 0, 0,
    CUSTOMSCREEN | SCREENQUIET, &font, 0, 0, 0};
static struct NewWindow nw = {0, 0, 320, 256, 6, 0,
    IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS,
    WFLG_BORDERLESS | WFLG_BACKDROP | WFLG_ACTIVATE | WFLG_RMBTRAP,
    0, 0, 0, 0, 0, 0, 0, 320, 256, CUSTOMSCREEN};

static void box(int x, int y, int w, int h, int color)
{
    SetAPen(rp, color);
    RectFill(rp, x, y, x + w - 1, y + h - 1);
}
static void label(int x, int baseline, int color, const char *s)
{
    int n = 0;
    while (s[n]) n++;
    SetAPen(rp, color);
    Move(rp, x, baseline);
    Text(rp, (CONST_STRPTR)s, n);
}
static void number(int x, int y, int color, unsigned char n)
{
    char text[3];
    if (n >= 10) { text[0] = '0' + n / 10; text[1] = '0' + n % 10; text[2] = 0; }
    else { text[0] = '0' + n; text[1] = 0; }
    label(x, y, color, text);
}
static void logo(void)
{
    static const unsigned char glyphs[3][7] = {
        {14,17,17,31,17,17,17}, {16,16,16,16,16,16,31}, {31,16,16,30,16,16,16}
    };
    int g, x, y;
    for (g = 0; g < 3; g++) {
        for (y = 0; y < 7; y++) for (x = 0; x < 5; x++)
            if (glyphs[g][y] & (16 >> x)) box(12 + g * 17 + x * 2, 13 + y * 2, 2, 2, 5);
        box(23 + g * 17, 25, 2, 2, 4);
    }
}
static void art(unsigned char game)
{
    int i, x, y;
    /* Original procedural pixel landscape; not game artwork. */
    box(204, 76, 108, 80, 11);
    for (i = 0; i < 24; i++) {
        x = 207 + ((i * 37 + game * 11) % 100);
        y = 80 + ((i * 19 + game * 7) % 43);
        box(x, y, 1, 1, i & 1 ? 13 : 6);
    }
    for (i = 0; i < 16; i++) {
        int width = i < 8 ? i + 2 : 17 - i;
        box(267 - width, 87 + i, width * 2, 1, i < 8 ? 7 : 10);
    }
    for (i = 0; i < 108; i++) {
        int h = (i < 44 ? i : 88 - i);
        if (h < 0) h = -h;
        box(204 + i, 143 - h / 3, 1, 13 + h / 3, 8);
        if (i > 28) box(204 + i, 153 - (i - 28) / 4, 1, 3 + (i - 28) / 4, 1);
    }
    box(204, 155, 108, 1, 4);
    label(208, 151, 5, "SAMPLE ART");
}
static void draw(void)
{
    static const char *tabs[4] = {"ALL", "ACTION", "RACING", "FAVS"};
    static const int tx[4] = {12, 65, 145, 234};
    static const int tw[4] = {41, 68, 77, 74};
    unsigned char game = alf_ui_game(&ui);
    unsigned char first = ui.selected >= 6 ? ui.selected - 5 : 0;
    int i;
    box(0, 0, 320, 256, 0);
    logo();
    label(150, 20, 6, "AMIGA LAUNCHER");
    label(150, 31, 3, "FIND YOUR NEXT");
    label(150, 40, 4, "ADVENTURE.");
    box(12, 45, 296, 1, 2);
    for (i = 0; i < 4; i++) {
        box(tx[i] - 4, 52, tw[i], 16, ui.filter == i ? 4 : 1);
        label(tx[i], 63, ui.filter == i ? 0 : 3, tabs[i]);
    }
    label(12, 79, 3, "YOUR COLLECTION");
    for (i = 0; i < 6 && i + first < ui.count; i++) {
        unsigned char idx = i + first, id = ui.ids[idx];
        int y = 85 + i * 21;
        int selected = ui.selected == idx;
        box(8, y, 188, 20, selected ? 4 : 0);
        if (selected) box(8, y, 2, 20, 5);
        label(16, y + 9, selected ? 0 : 6, alf_games[id].title);
        label(16, y + 18, selected ? 11 : 3, alf_games[id].genre);
        if (alf_games[id].favourite) label(184, y + 9, selected ? 0 : 14, "*");
    }
    if (!ui.count) {
        label(16, 110, 6, "NO FAVOURITES");
        label(16, 127, 3, "PRESS F ON A GAME");
    }
    if (game != ALF_NO_GAME) {
        art(game);
        label(204, 171, 6, alf_games[game].year);
        label(204, 184, 3, alf_games[game].genre);
        number(204, 197, 4, alf_games[game].disks);
        label(220, 197, 3, "DISKS");
        box(204, 205, 108, 16, 4);
        label(218, 216, 0, "PLAY  >");
    }
    box(8, 225, 304, 1, 2);
    number(12, 238, 4, ui.count);
    label(28, 238, 3, "GAMES");
    label(108, 238, 4, "SAMPLE LIBRARY");
    label(12, 251, 6, "ARROWS MOVE  ENTER PLAY  F FAV");
    if (ui.modal && game != ALF_NO_GAME) {
        box(14, 88, 292, 108, 4);
        box(16, 90, 288, 104, 1);
        label(30, 108, 5, "READY FOR ADVENTURE");
        label(30, 129, 6, alf_games[game].title);
        label(30, 147, 14, "SIMULATED SELECTION");
        label(30, 160, 3, "NO GOTEK COMMAND WAS SENT");
        label(30, 182, 5, "ENTER / ESC TO RETURN");
    }
}
static int rawkey(UWORD code)
{
    if (code & 0x80) return 0;
    switch (code) {
    case 0x4c: return alf_ui_action(&ui, ALF_UP);
    case 0x4d: return alf_ui_action(&ui, ALF_DOWN);
    case 0x4f: return alf_ui_action(&ui, ALF_PREV_FILTER);
    case 0x4e: return alf_ui_action(&ui, ALF_NEXT_FILTER);
    case 0x23: return alf_ui_action(&ui, ALF_FAVOURITE);
    case 0x44: case 0x43: case 0x40: return alf_ui_action(&ui, ALF_PLAY);
    case 0x45: return alf_ui_action(&ui, ALF_BACK);
    default: return 0;
    }
}
static int mouse(int x, int y)
{
    int i;
    if (ui.modal) return alf_ui_action(&ui, ALF_BACK);
    if (y >= 52 && y < 68) {
        int target = x < 57 ? 0 : x < 137 ? 1 : x < 226 ? 2 : 3;
        while (ui.filter != target) alf_ui_action(&ui, ALF_NEXT_FILTER);
        return 1;
    }
    if (x >= 204 && x < 312 && y >= 205 && y < 221) return alf_ui_action(&ui, ALF_PLAY);
    if (x >= 8 && x < 196 && y >= 85 && y < 211) {
        unsigned char first = ui.selected >= 6 ? ui.selected - 5 : 0;
        i = first + (y - 85) / 21;
        return alf_ui_select(&ui, (unsigned char)i);
    }
    return 0;
}
void ui_main(void)
{
    struct IntuiMessage *message;
    unsigned int previous = 0, held = 0;
    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 0);
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 0);
    if (!IntuitionBase || !GfxBase) return;
    screen = OpenScreen(&ns);
    if (!screen) return;
    nw.Screen = screen;
    window = OpenWindow(&nw);
    if (!window) { CloseScreen(screen); return; }
    rp = window->RPort;
    SetDrMd(rp, JAM1);
    LoadRGB4(&screen->ViewPort, palette, 16);
    alf_ui_init(&ui);
    draw();
#ifdef ALF_UI_SMOKE
    /* Test-only scripted calls use the same input adapters and renderer.
     * Break after completed frames so the host can read actual chip planes. */
    {
        extern void alf_smoke_break(struct BitMap *bitmap);
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        rawkey(0x4d); draw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        rawkey(0x44); draw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        rawkey(0x45); mouse(250, 58); rawkey(0x23); draw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        mouse(20, 58); mouse(20, 115); draw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
    }
#endif
    for (;;) {
        int dirty = 0;
        unsigned int joy, state = 0;
        WaitTOF();
        while ((message = (struct IntuiMessage *)GetMsg(window->UserPort))) {
            ULONG type = message->Class;
            UWORD code = message->Code;
            WORD x = message->MouseX, y = message->MouseY;
            ReplyMsg((struct Message *)message);
            if (type == IDCMP_RAWKEY) dirty |= rawkey(code);
            if (type == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) dirty |= mouse(x, y);
        }
        /* Port 2 digital joystick; Intuition continues owning keyboard/mouse. */
        joy = *(volatile UWORD *)0xdff00c;
        if (((joy >> 9) ^ (joy >> 8)) & 1) state |= 1;
        if (((joy >> 1) ^ joy) & 1) state |= 2;
        if (joy & 0x200) state |= 4;
        if (joy & 2) state |= 8;
        if (!(*(volatile UBYTE *)0xbfe001 & 0x80)) state |= 16;
        if (state != previous) held = 0;
        if (state && (!held || (held >= 18 && !(held & 3)))) {
            if (state & 1) dirty |= alf_ui_action(&ui, ALF_UP);
            else if (state & 2) dirty |= alf_ui_action(&ui, ALF_DOWN);
            else if (!held && (state & 4)) dirty |= alf_ui_action(&ui, ALF_PREV_FILTER);
            else if (!held && (state & 8)) dirty |= alf_ui_action(&ui, ALF_NEXT_FILTER);
            if (!held && (state & 16)) dirty |= alf_ui_action(&ui, ALF_PLAY);
        }
        if (state && held < 1000) held++;
        previous = state;
        if (dirty) draw();
    }
}
