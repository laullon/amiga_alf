/* Native, no-Workbench UI spike. Uses V34-era Intuition/graphics calls. */
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/memory.h>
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
static struct RastPort preview_port;
static struct BitMap preview_bitmap;
static int origin_x, origin_y;
static struct alf_ui displayed;
static unsigned int displayed_favourites;
struct TextFont *alf_open_compact_font(void);
static struct alf_ui ui;
enum pen {
    INK, PANEL, RULE, MUTED, MINT, HIGHLIGHT, WHITE, GOLD,
    RIDGE, PLUM, CORAL, SKY, SLATE, BLUE, ROSE, DARK
};
enum {
    TAB_Y = 47, TAB_HEIGHT = 18, LIST_X = 8, LIST_Y = 86,
    LIST_WIDTH = 165, ROW_STEP = 22, ROW_HEIGHT = 20,
    CARD_X = 184, CARD_Y = 73, CARD_WIDTH = 128, CARD_HEIGHT = 145,
    DEPTH = 4, PREVIEW_PLANE_BYTES = CARD_WIDTH / 8 * CARD_HEIGHT,
    PLAY_X = 190, PLAY_Y = 195, PLAY_WIDTH = 116, PLAY_HEIGHT = 18,
    ART_X = 188, ART_Y = 77, ART_WIDTH = 120, ART_HEIGHT = 70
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
    x -= origin_x;
    y -= origin_y;
    RectFill(rp, x, y, x + w - 1, y + h - 1);
}
static void label(int x, int baseline, int color, const char *s)
{
    int n = 0;
    while (s[n]) n++;
    SetAPen(rp, color);
    Move(rp, x - origin_x, baseline - origin_y);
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
static void line(int x0, int y0, int x1, int y1, int color)
{
    SetAPen(rp, color);
    Move(rp, ART_X + x0 - origin_x, ART_Y + y0 - origin_y);
    Draw(rp, ART_X + x1 - origin_x, ART_Y + y1 - origin_y);
}
static void pixel_box(int x, int y, int w, int h, int color)
{
    box(ART_X + x, ART_Y + y, w, h, color);
}
static void sky(unsigned int game)
{
    int i;
    pixel_box(0, 0, ART_WIDTH, ART_HEIGHT, SKY);
    pixel_box(0, 0, ART_WIDTH, 19, INK);
    pixel_box(0, 19, ART_WIDTH, 2, PANEL);
    for (i = 0; i < 29; i++) {
        int x = 2 + (i * 43 + game * 17) % 115;
        int y = 2 + (i * 23 + game * 3) % 46;
        pixel_box(x, y, 1, 1, i % 4 ? BLUE : WHITE);
    }
}
static void planet(int cx, int cy)
{
    int row;
    static const unsigned char half_width[] = {4,6,8,9,10,10,11,11,11,11,11,11,10,10,9,8,6,4};
    for (row = 0; row < (int)sizeof(half_width); row++) {
        int half = half_width[row];
        pixel_box(cx - half, cy + row, 2 * half, 1, row < 7 ? GOLD : row < 13 ? CORAL : PLUM);
    }
    line(cx - 16, cy + 14, cx + 17, cy + 5, ROSE);
    line(cx - 13, cy + 16, cx + 15, cy + 8, PLUM);
}
static void terrain(int baseline, int shift, int color)
{
    int x;
    for (x = 0; x < ART_WIDTH; x++) {
        int hill = (x + shift) % 48;
        if (hill > 24) hill = 48 - hill;
        pixel_box(x, baseline - hill / 2, 1, ART_HEIGHT - baseline + hill / 2, color);
    }
}
static void space_scene(unsigned char game)
{
    static const unsigned char ship[] = {0x18,0x3c,0x3c,0x7e,0xff,0xff,0x66,0x24};
    int x, y;
    sky(game);
    planet(86 - game * 3, 11);
    terrain(61, 8 + game * 7, PLUM);
    terrain(68, 34 + game, RIDGE);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            if (ship[y] & (128 >> x))
                pixel_box(36 + 2 * x, 30 + 2 * y, 2, 2, y < 4 ? WHITE : MINT);
        }
    }
    pixel_box(42, 37, 4, 4, SLATE);
    pixel_box(44, 46, 2, 9, CORAL);
    pixel_box(44, 46, 2, 4, GOLD);
}
static void racing_scene(unsigned char game)
{
    int y, horizon = 31, center = game == 1 ? 61 : 54;
    sky(game);
    planet(game == 1 ? 94 : 23, 8);
    terrain(48, 16, PLUM);
    for (y = horizon; y < ART_HEIGHT; y++) {
        int d = y - horizon;
        int edge = 2 + d;
        int mid = center + d / 7;
        if (y >= 49) pixel_box(0, y, ART_WIDTH, 1, (y & 4) ? PANEL : RIDGE);
        pixel_box(mid - edge, y, edge * 2, 1, DARK);
        pixel_box(mid - edge, y, 2, 1, (y & 4) ? CORAL : GOLD);
        pixel_box(mid + edge - 2, y, 2, 1, (y & 4) ? CORAL : GOLD);
        if (y & 4) pixel_box(mid - 1, y, 2, 1, MUTED);
    }
    pixel_box(56, 55, 17, 7, game == 1 ? CORAL : BLUE);
    pixel_box(59, 52, 11, 5, MUTED);
    pixel_box(61, 53, 7, 3, SKY);
    pixel_box(56, 61, 4, 3, DARK);
    pixel_box(69, 61, 4, 3, DARK);
    pixel_box(57, 57, 3, 2, GOLD);
    pixel_box(69, 57, 3, 2, GOLD);
}
static void ruins_scene(unsigned char game)
{
    int i;
    sky(game);
    planet(21 + game * 5, 9);
    terrain(55, game * 7, PLUM);
    terrain(64, 11, RIDGE);
    pixel_box(76, 43, 26, 19, SLATE);
    pixel_box(79, 35, 20, 8, BLUE);
    pixel_box(83, 31, 12, 4, MUTED);
    pixel_box(86, 45, 6, 17, DARK);
    for (i = 0; i < 3; i++) {
        pixel_box(16 + i * 19, 53 + i * 2, 11, 4, MINT);
        pixel_box(19 + i * 19, 57 + i * 2, 5, 5, SLATE);
    }
    pixel_box(0, 66, ART_WIDTH, 4, INK);
}
static void arena_scene(unsigned char game)
{
    int y;
    sky(game);
    pixel_box(0, 29, ART_WIDTH, 13, PLUM);
    for (y = 30; y < 40; y += 3)
        line(0, y, ART_WIDTH - 1, y, RIDGE);
    pixel_box(0, 42, ART_WIDTH, 28, SLATE);
    line(48, 44, 20, 69, MINT);
    line(72, 44, 100, 69, MINT);
    line(41, 52, 79, 52, BLUE);
    line(31, 61, 89, 61, BLUE);
    pixel_box(51, 36, 18, 3, WHITE);
    pixel_box(51, 39, 2, 8, WHITE);
    pixel_box(67, 39, 2, 8, WHITE);
    pixel_box(59, 57, 3, 3, GOLD);
    pixel_box(57, 61, 6, 6, game == 4 ? CORAL : ROSE);
}
static void art(unsigned char game)
{
    if (game == 1 || game == 7) racing_scene(game);
    else if (game == 4 || game == 6) arena_scene(game);
    else if (game == 2 || game == 3 || game == 5) ruins_scene(game);
    else space_scene(game);
    pixel_box(0, ART_HEIGHT - 1, ART_WIDTH, 1, RULE);
}
static void draw_row(int row)
{
    unsigned char index = row + ui.first, id = ui.ids[index];
    int y = LIST_Y + row * ROW_STEP;
    int selected = ui.selected == index;
    box(LIST_X, y, LIST_WIDTH, ROW_HEIGHT, selected ? MINT : PANEL);
    if (selected) box(LIST_X, y, 2, ROW_HEIGHT, HIGHLIGHT);
    label(17, y + 9, selected ? INK : WHITE, alf_games[id].title);
    label(17, y + 17, selected ? INK : MUTED, alf_games[id].genre);
    if (alf_games[id].favourite) label(161, y + 9, selected ? INK : GOLD, "*");
}
static void draw_list(void)
{
    int row;
    box(LIST_X, 69, 172, 150, INK);
    label(LIST_X, 78, MUTED, "GAMES");
    number(155, 78, MUTED, ui.count);
    for (row = 0; row < ALF_VISIBLE_ROWS && row + ui.first < ui.count; row++)
        draw_row(row);
    if (ui.count > ALF_VISIBLE_ROWS) {
        int height = ROW_STEP * ALF_VISIBLE_ROWS - 2;
        int thumb = height * ALF_VISIBLE_ROWS / ui.count;
        int offset = (height - thumb) * ui.first / (ui.count - ALF_VISIBLE_ROWS);
        box(177, LIST_Y, 2, height, RULE);
        box(177, LIST_Y + offset, 2, thumb, MINT);
    }
    if (!ui.count) {
        label(16, 110, WHITE, "NO FAVOURITES");
        label(16, 129, MUTED, "ADD WITH F IN ALL");
    }
}
static void paint_preview(unsigned char game)
{
    box(CARD_X, CARD_Y, CARD_WIDTH, CARD_HEIGHT, PANEL);
    if (game == ALF_NO_GAME) {
        label(200, 124, MUTED, "NO GAME");
        label(200, 140, MUTED, "SELECTED");
        return;
    }
    art(game);
    label(191, 157, MUTED, "ILLUSTRATION");
    label(191, 175, WHITE, alf_games[game].year);
    number(250, 175, GOLD, alf_games[game].disks);
    label(263, 175, MUTED, alf_games[game].disks == 1 ? "DISK" : "DISKS");
    box(PLAY_X, PLAY_Y, PLAY_WIDTH, PLAY_HEIGHT, MINT);
    label(PLAY_X + (PLAY_WIDTH - TextLength(rp, (CONST_STRPTR)"PLAY DEMO >", 11)) / 2,
          207, INK, "PLAY DEMO >");
}
static void init_preview(struct TextFont *text_font)
{
    UBYTE *pixels;
    int i;
    /* The classic planar buffer works on our Kickstart target. Newer graphics
     * drivers can draw the card directly on the screen's own RastPort. */
    if (GfxBase->LibNode.lib_Version >= 39) return;
    pixels = AllocMem(DEPTH * PREVIEW_PLANE_BYTES, MEMF_CHIP | MEMF_CLEAR);
    if (!pixels) return;
    InitBitMap(&preview_bitmap, DEPTH, CARD_WIDTH, CARD_HEIGHT);
    for (i = 0; i < DEPTH; i++)
        preview_bitmap.Planes[i] = pixels + i * PREVIEW_PLANE_BYTES;
    InitRastPort(&preview_port);
    preview_port.BitMap = &preview_bitmap;
    SetFont(&preview_port, text_font);
    SetDrMd(&preview_port, JAM1);
}
static void draw_preview(unsigned char game)
{
    if (!preview_port.BitMap) {
        paint_preview(game);
        return;
    }
    /* Assemble the whole card off screen so its background never flashes. */
    WaitBlit();
    rp = &preview_port;
    origin_x = CARD_X;
    origin_y = CARD_Y;
    paint_preview(game);
    origin_x = origin_y = 0;
    rp = window->RPort;
    WaitBlit();
    BltBitMapRastPort(&preview_bitmap, 0, 0, rp, CARD_X, CARD_Y, CARD_WIDTH, CARD_HEIGHT, 0xc0);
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
    draw_list();
    draw_preview(alf_ui_game(&ui));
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
    int changed_game = game != alf_ui_game(&displayed);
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
        draw_list();
    } else {
        for (row = 0; row < ALF_VISIBLE_ROWS && row + ui.first < ui.count; row++) {
            unsigned char index = row + ui.first;
            if ((index == ui.selected) != (index == displayed.selected)
                || (changed_favourites & (1u << ui.ids[index])))
                draw_row(row);
        }
    }
    if (uncovered || changed_game) draw_preview(game);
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
void ui_main(void)
{
    struct IntuiMessage *message;
    struct TextFont *compact;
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
    compact = alf_open_compact_font();
    if (compact) SetFont(rp, compact);
    init_preview(rp->Font);
    SetDrMd(rp, JAM1);
    LoadRGB4(&screen->ViewPort, palette, 16);
    alf_ui_init(&ui);
    CopyMem(&ui, &displayed, sizeof(displayed));
    displayed_favourites = favourites();
    draw_static();
#ifdef ALF_UI_SMOKE
    /* Test-only scripted calls use the same input adapters and renderer.
     * Break after completed frames so the host can read actual chip planes. */
    {
        extern void alf_smoke_break(struct BitMap *bitmap);
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        rawkey(0x4d); redraw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        rawkey(0x44); redraw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        rawkey(0x45); redraw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        rawkey(0x23); redraw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        rawkey(0x23); mouse(250, 58); rawkey(0x23); redraw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        mouse(20, 58); mouse(20, 115); redraw();
        WaitTOF(); WaitTOF(); alf_smoke_break(rp->BitMap);
        for (int step = 0; step < 6; step++) rawkey(0x4d);
        rawkey(0x4c); redraw();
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
        if (dirty) redraw();
    }
}
