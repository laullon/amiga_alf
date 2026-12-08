/* Native, no-Workbench UI spike. Uses V34-era Intuition/graphics calls. */
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/interrupts.h>
#include <hardware/intbits.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfxbase.h>
#include <graphics/text.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include "model.h"
#include "preview_format.h"
#include "preview_data.inc"

struct ExecBase *SysBase;
struct GfxBase *GfxBase;
struct IntuitionBase *IntuitionBase;
static struct Screen *screen;
static struct Window *window;
static struct RastPort *rp;
static struct BitMap preview_bitmap;
static UBYTE *preview_pixels;
static int cached_previews;
static struct BitMap row_bitmap;
static UBYTE *row_tiles;
static struct alf_ui displayed;
static unsigned int displayed_favourites;
struct TextFont *alf_open_compact_font(void);
static struct alf_ui ui;
enum {
    TAB_Y = 47, TAB_HEIGHT = 18, LIST_X = 8, LIST_Y = 86,
    LIST_WIDTH = 165, ROW_STEP = 22, ROW_HEIGHT = 20,
    ROW_PLANE_BYTES = ((LIST_WIDTH + 15) / 16 * 2) * ROW_HEIGHT,
    ROW_BYTES = ROW_PLANE_BYTES * DEPTH,
    CARD_X = 184, CARD_Y = 73, CARD_WIDTH = 128, CARD_HEIGHT = 145,
    PLAY_X = 190, PLAY_Y = 195, PLAY_WIDTH = 116, PLAY_HEIGHT = 18,
    ART_X = 188, ART_Y = 77
};
static const int tab_edges[5] = {8, 62, 137, 212, 312};
static const UWORD palette[16] = {
#include "palette.inc"
};
static struct TextAttr font = {(STRPTR)"topaz.font", 8, 0, FPF_ROMFONT};
static struct NewScreen ns = {0, 0, 320, 256, DEPTH, 6, 0, 0,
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
static int inside(int x, int y, int left, int top, int width, int height)
{
    return x >= left && x < left + width && y >= top && y < top + height;
}
static void logo(void)
{
    static const unsigned char glyphs[3][7] = {
        {14,17,17,31,17,17,17}, {16,16,16,16,16,16,31}, {31,16,16,30,16,16,16}
    };
    int glyph, x, y;
    for (glyph = 0; glyph < 3; glyph++) {
        for (y = 0; y < 7; y++) {
            for (x = 0; x < 5; x++) {
                if (glyphs[glyph][y] & (16 >> x))
                    box(12 + glyph * 24 + x * 3, 10 + y * 3, 3, 3, HIGHLIGHT);
            }
        }
        box(30 + glyph * 24, 28, 3, 3, MINT);
    }
}
static void set_planes(struct BitMap *bitmap, UBYTE *pixels, unsigned int plane_bytes)
{
    unsigned int plane;
    for (plane = 0; plane < DEPTH; plane++)
        bitmap->Planes[plane] = pixels + plane * plane_bytes;
}
static void paint_row(unsigned char id, int selected, int x, int y)
{
    box(x, y, LIST_WIDTH, ROW_HEIGHT, selected ? MINT : PANEL);
    if (selected) box(x, y, 2, ROW_HEIGHT, HIGHLIGHT);
    label(x + 9, y + 9, selected ? INK : WHITE, alf_games[id].title);
    label(x + 9, y + 17, selected ? INK : MUTED, alf_games[id].genre);
}
static void init_rows(void)
{
    struct RastPort tile_port;
    struct RastPort *screen_port = rp;
    unsigned int game, selected;
    row_tiles = AllocMem(ALF_GAME_COUNT * 2 * ROW_BYTES, MEMF_CHIP | MEMF_CLEAR);
    if (!row_tiles) return;
    InitBitMap(&row_bitmap, DEPTH, LIST_WIDTH, ROW_HEIGHT);
    InitRastPort(&tile_port);
    tile_port.BitMap = &row_bitmap;
    SetFont(&tile_port, screen_port->Font);
    SetDrMd(&tile_port, JAM1);
    rp = &tile_port;
    for (game = 0; game < ALF_GAME_COUNT; game++) {
        for (selected = 0; selected < 2; selected++) {
            WaitBlit();
            set_planes(&row_bitmap, row_tiles + (game * 2 + selected) * ROW_BYTES, ROW_PLANE_BYTES);
            paint_row(game, selected, 0, 0);
        }
    }
    WaitBlit();
    rp = screen_port;
}
static void draw_row(int row)
{
    unsigned char index = row + ui.first, id = ui.ids[index];
    int y = LIST_Y + row * ROW_STEP;
    int selected = ui.selected == index;
    if (row_tiles) {
        WaitBlit();
        set_planes(&row_bitmap, row_tiles + (id * 2 + selected) * ROW_BYTES, ROW_PLANE_BYTES);
        BltBitMapRastPort(&row_bitmap, 0, 0, rp, LIST_X, y, LIST_WIDTH, ROW_HEIGHT, 0xc0);
    } else {
        paint_row(id, selected, LIST_X, y);
    }
    if (alf_games[id].favourite) label(161, y + 9, selected ? INK : GOLD, "*");
}
static void draw_list(int restore)
{
    int row;
    if (restore || !ui.count || !displayed.count) {
        box(LIST_X, 69, 172, 150, INK);
        label(LIST_X, 78, MUTED, "GAMES");
    } else if (ui.count != displayed.count) {
        box(155, 69, 18, 12, INK);
    }
    if (restore || !ui.count || ui.count != displayed.count)
        number(155, 78, MUTED, ui.count);
    for (row = 0; row < ALF_VISIBLE_ROWS && row + ui.first < ui.count; row++)
        draw_row(row);
    if (!restore && ui.count && displayed.count && row < ALF_VISIBLE_ROWS)
        box(LIST_X, LIST_Y + row * ROW_STEP, LIST_WIDTH, (ALF_VISIBLE_ROWS - row) * ROW_STEP, INK);
    if (ui.count > ALF_VISIBLE_ROWS) {
        int height = ROW_STEP * ALF_VISIBLE_ROWS - 2;
        int thumb = height * ALF_VISIBLE_ROWS / ui.count;
        int offset = (height - thumb) * ui.first / (ui.count - ALF_VISIBLE_ROWS);
        box(177, LIST_Y, 2, height, RULE);
        box(177, LIST_Y + offset, 2, thumb, MINT);
    } else if (displayed.count > ALF_VISIBLE_ROWS) {
        box(177, LIST_Y, 2, ROW_STEP * ALF_VISIBLE_ROWS - 2, INK);
    }
    if (!ui.count) {
        label(16, 110, WHITE, "NO FAVOURITES");
        label(16, 129, MUTED, "ADD WITH F IN ALL");
    }
}
static void unpack_art(unsigned char game, UBYTE *out)
{
    const UBYTE *data = alf_art_data + alf_art_offsets[game];
    const UBYTE *end = alf_art_data + alf_art_offsets[game + 1];
    while (data < end) {
        unsigned int packet = *data++;
        unsigned int count = (packet & 127) + 1;
        if (packet & 128) {
            UBYTE value = *data++;
            while (count--) *out++ = value;
        } else {
            while (count--) *out++ = *data++;
        }
    }
}
static void paint_preview_details(unsigned char game, int x, int y)
{
    box(x, y + ART_HEIGHT, ART_WIDTH, TILE_HEIGHT - ART_HEIGHT, PANEL);
    label(x + 3, y + 80, MUTED, "ILLUSTRATION");
    label(x + 3, y + 98, WHITE, alf_games[game].year);
    number(x + 62, y + 98, GOLD, alf_games[game].disks);
    label(x + 75, y + 98, MUTED, alf_games[game].disks == 1 ? "DISK" : "DISKS");
}
static void init_preview(void)
{
    struct RastPort tile_port;
    struct RastPort *screen_port = rp;
    unsigned int game;
    preview_pixels = AllocMem(ALF_GAME_COUNT * TILE_BYTES, MEMF_CHIP);
    if (preview_pixels) cached_previews = 1;
    else preview_pixels = AllocMem(TILE_BYTES, MEMF_CHIP);
    if (!preview_pixels) return;
    InitBitMap(&preview_bitmap, DEPTH, ART_WIDTH, TILE_HEIGHT);
    if (!cached_previews) return;

    InitRastPort(&tile_port);
    tile_port.BitMap = &preview_bitmap;
    SetFont(&tile_port, screen_port->Font);
    SetDrMd(&tile_port, JAM1);
    rp = &tile_port;
    for (game = 0; game < ALF_GAME_COUNT; game++) {
        UBYTE *pixels = preview_pixels + game * TILE_BYTES;
        WaitBlit();
        unpack_art(game, pixels);
        set_planes(&preview_bitmap, pixels, TILE_PLANE_BYTES);
        paint_preview_details(game, 0, 0);
    }
    WaitBlit();
    rp = screen_port;
}
static void draw_art(unsigned char game)
{
    UBYTE *pixels;
    if (!preview_pixels) {
        box(ART_X, ART_Y, ART_WIDTH, ART_HEIGHT, INK);
        label(ART_X + 8, ART_Y + 38, MUTED, "NO PREVIEW");
        paint_preview_details(game, ART_X, ART_Y);
        return;
    }
    /* Wait before changing plane pointers or reusing the decode buffer. */
    WaitBlit();
    pixels = preview_pixels;
    if (cached_previews) pixels += game * TILE_BYTES;
    else unpack_art(game, pixels);
    set_planes(&preview_bitmap, pixels, TILE_PLANE_BYTES);
    BltBitMapRastPort(&preview_bitmap, 0, 0, rp, ART_X, ART_Y, ART_WIDTH,
                     cached_previews ? TILE_HEIGHT : ART_HEIGHT, 0xc0);
    if (!cached_previews) paint_preview_details(game, ART_X, ART_Y);
}
static void draw_preview(unsigned char game, int restore)
{
    if (restore || game == ALF_NO_GAME)
        box(CARD_X, CARD_Y, CARD_WIDTH, CARD_HEIGHT, PANEL);
    if (game == ALF_NO_GAME) {
        label(200, 124, MUTED, "NO GAME");
        label(200, 140, MUTED, "SELECTED");
        return;
    }
    draw_art(game);
    if (restore) {
        box(PLAY_X, PLAY_Y, PLAY_WIDTH, PLAY_HEIGHT, MINT);
        label(PLAY_X + (PLAY_WIDTH - TextLength(rp, (CONST_STRPTR)"PLAY DEMO >", 11)) / 2,
              207, INK, "PLAY DEMO >");
    }
}
static void draw_tab(int index)
{
    static const char *names[] = {"ALL", "ACTION", "RACING", "FAVS"};
    int x = tab_edges[index];
    int selected = ui.filter == index;
    box(x, TAB_Y, tab_edges[index + 1] - x - 4, TAB_HEIGHT, selected ? MINT : PANEL);
    label(x + 7, TAB_Y + 12, selected ? INK : MUTED, names[index]);
}
static void draw_dialog(unsigned char game)
{
    box(34, 88, 252, 104, MINT);
    box(36, 90, 248, 100, PANEL);
    label(48, 110, GOLD, "SIMULATED LAUNCH");
    label(48, 133, WHITE, alf_games[game].title);
    label(48, 151, MUTED, "NO DISK WAS LOADED");
    box(48, 161, 224, 1, RULE);
    label(48, 179, HIGHLIGHT, "ENTER / ESC TO RETURN");
}
static void draw_static(void)
{
    int i;
    box(0, 0, 320, 256, INK);
    logo();
    label(106, 22, WHITE, "AMIGA GAME LIBRARY");
    box(8, 39, 304, 1, RULE);
    for (i = 0; i < 4; i++) draw_tab(i);
    draw_list(1);
    draw_preview(alf_ui_game(&ui), 1);
    box(8, 224, 304, 1, RULE);
    label(8, 237, WHITE, "ARROWS MOVE / FILTER   ENTER PLAY");
    label(8, 249, GOLD, "F FAVOURITE");
    label(200, 249, MUTED, "SAMPLE LIBRARY");
}
static unsigned int favourites(void)
{
    unsigned int mask = 0;
    int i;
    for (i = 0; i < ALF_GAME_COUNT; i++) {
        if (alf_games[i].favourite) mask |= 1u << i;
    }
    return mask;
}
static int list_changed(void)
{
    int i;
    if (ui.count != displayed.count || ui.first != displayed.first || ui.filter != displayed.filter)
        return 1;
    for (i = ui.first; i < ui.count && i < ui.first + ALF_VISIBLE_ROWS; i++) {
        if (ui.ids[i] != displayed.ids[i]) return 1;
    }
    return 0;
}
static void redraw(void)
{
    unsigned char game = alf_ui_game(&ui);
    unsigned int current_favourites = favourites();
    unsigned int changed_favourites = current_favourites ^ displayed_favourites;
    unsigned char previous_game = alf_ui_game(&displayed);
    int uncovered = displayed.modal && !ui.modal;
    int row;

    if (ui.filter != displayed.filter) {
        draw_tab(displayed.filter);
        draw_tab(ui.filter);
    }
    if (uncovered) {
        /* Restore the gap between the two panels as well as their contents. */
        box(180, 88, CARD_X - 180, 104, INK);
    }
    if (uncovered || list_changed()) {
        draw_list(uncovered);
    } else {
        for (row = 0; row < ALF_VISIBLE_ROWS && row + ui.first < ui.count; row++) {
            unsigned char index = row + ui.first;
            if ((index == ui.selected) != (index == displayed.selected)
                || (changed_favourites & (1u << ui.ids[index])))
                draw_row(row);
        }
    }
    if (uncovered || game != previous_game)
        draw_preview(game, uncovered || previous_game == ALF_NO_GAME);
    if (ui.modal && game != ALF_NO_GAME) draw_dialog(game);
    CopyMem(&ui, &displayed, sizeof(displayed));
    displayed_favourites = current_favourites;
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
    int tab;
    if (ui.modal) return alf_ui_action(&ui, ALF_BACK);
    for (tab = 0; tab < 4; tab++) {
        int left = tab_edges[tab];
        if (inside(x, y, left, TAB_Y, tab_edges[tab + 1] - left - 4, TAB_HEIGHT)) {
            if (ui.filter == tab) return 0;
            while (ui.filter != tab) alf_ui_action(&ui, ALF_NEXT_FILTER);
            return 1;
        }
    }
    if (inside(x, y, PLAY_X, PLAY_Y, PLAY_WIDTH, PLAY_HEIGHT))
        return alf_ui_action(&ui, ALF_PLAY);
    if (inside(x, y, LIST_X, LIST_Y, LIST_WIDTH, ALF_VISIBLE_ROWS * ROW_STEP)
        && (y - LIST_Y) % ROW_STEP < ROW_HEIGHT)
        return alf_ui_select(&ui, ui.first + (y - LIST_Y) / ROW_STEP);
    return 0;
}
/* The assembly interrupt server reads these fields at offsets 0, 4 and 8. */
static struct {
    struct Task *task;
    ULONG mask;
    volatile ULONG frames;
} vblank;
static struct Interrupt vblank_server;
extern void alf_vblank(void);

static void install_vblank(void)
{
    LONG signal_bit = AllocSignal(-1);
    if (signal_bit < 0) return;
    vblank.task = FindTask(0);
    vblank.mask = 1UL << signal_bit;
    vblank_server.is_Node.ln_Type = NT_INTERRUPT;
    vblank_server.is_Node.ln_Pri = -10;
    vblank_server.is_Node.ln_Name = "A.L.F. joystick tick";
    vblank_server.is_Data = &vblank;
    vblank_server.is_Code = alf_vblank;
    AddIntServer(INTB_VERTB, &vblank_server);
}
#ifdef ALF_UI_SMOKE
static ULONG scanlines(void)
{
    ULONG frames, beam;
    do {
        frames = vblank.frames;
        beam = *(volatile ULONG *)0xdff004;
    } while (frames != vblank.frames);
    /* The smoke runner explicitly uses non-interlaced PAL on an A500 profile. */
    return frames * 312 + ((beam >> 8) & 511);
}
static void capture_frame(ULONG start)
{
    extern void alf_smoke_break(struct BitMap *bitmap, ULONG elapsed);
    ULONG elapsed;
    WaitBlit();
    elapsed = scanlines() - start;
    WaitTOF();
    WaitTOF();
    alf_smoke_break(rp->BitMap, elapsed);
}
#endif
void ui_main(void)
{
    struct IntuiMessage *message;
    struct TextFont *compact;
    ULONG input_mask;
#ifdef ALF_UI_SMOKE
    ULONG start;
#endif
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
    input_mask = 1UL << window->UserPort->mp_SigBit;
    install_vblank();
    compact = alf_open_compact_font();
    if (compact) SetFont(rp, compact);
    SetDrMd(rp, JAM1);
    LoadRGB4(&screen->ViewPort, palette, 16);
    alf_ui_init(&ui);
    CopyMem(&ui, &displayed, sizeof(displayed));
    displayed_favourites = favourites();
#ifdef ALF_UI_SMOKE
    WaitTOF();
    start = scanlines();
#endif
    init_preview();
    init_rows();
    draw_static();
#ifdef ALF_UI_SMOKE
    /* Test-only scripted calls use the same input adapters and renderer.
     * Break after completed frames so the host can read actual chip planes. */
    {
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        rawkey(0x4d); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        rawkey(0x44); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        rawkey(0x45); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        rawkey(0x23); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        rawkey(0x23); mouse(250, 58); rawkey(0x23); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        mouse(20, 58); mouse(20, 115); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        for (int step = 0; step < 6; step++) rawkey(0x4d);
        rawkey(0x4c); redraw();
        capture_frame(start);
    }
#endif
    for (;;) {
        int dirty = 0;
        ULONG signals = 0;
        if (vblank.mask) signals = Wait(input_mask | vblank.mask);
        else WaitTOF();
        while ((message = (struct IntuiMessage *)GetMsg(window->UserPort))) {
            ULONG type = message->Class;
            UWORD code = message->Code;
            WORD x = message->MouseX, y = message->MouseY;
            ReplyMsg((struct Message *)message);
            if (type == IDCMP_RAWKEY) dirty |= rawkey(code);
            if (type == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) dirty |= mouse(x, y);
        }
        if (!vblank.mask || (signals & vblank.mask)) {
            /* Port 2 digital joystick runs at video cadence. */
            unsigned int state = 0;
            unsigned int joy = *(volatile UWORD *)0xdff00c;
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
        }
        if (dirty) redraw();
    }
}
