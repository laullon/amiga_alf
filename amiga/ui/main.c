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
#ifdef ALF_GOTEK_LAUNCHER
#include "../probe/direct_read.h"
#ifdef ALF_USB_CATALOG
static struct alf_launch_target alf_game_targets[ALF_GAME_COUNT];
static struct alf_catalog_game catalog_games[ALF_GAME_COUNT];
static char catalog_text[ALF_CATALOG_BYTES];
static const char *catalog_error;
static struct alf_catalog_timing catalog_timing;
static unsigned int catalog_timer_hz;
#ifdef ALF_CATALOG_SPEED_TEST
static ULONG catalog_probe_scanlines;
#endif
#elif defined(ALF_GOTEK_GAMES)
extern const struct alf_launch_target alf_game_targets[ALF_GAME_COUNT];
#endif
static struct IOStdReq *launcher_disk;
static const char *launch_error;
static int launch_needs_restore;
#ifdef ALF_UI_SMOKE
static ULONG launch_result;
#endif
#endif

struct ExecBase *SysBase;
struct GfxBase *GfxBase;
struct IntuitionBase *IntuitionBase;
static struct Screen *screen;
static struct Window *window;
static struct RastPort *rp;
static struct BitMap row_bitmap;
static UBYTE *row_tiles;
static struct alf_ui displayed;
#ifndef ALF_GOTEK_LAUNCHER
static unsigned int displayed_favourites;
#endif
struct TextFont *alf_open_compact_font(void);
static struct alf_ui ui;
enum pen { INK, PANEL, RULE, MUTED, MINT, HIGHLIGHT, WHITE, GOLD };
enum {
    DEPTH = 3, TAB_Y = 47, TAB_HEIGHT = 18, LIST_X = 8, LIST_Y = 86,
    LIST_WIDTH = 296, ROW_STEP = 22, ROW_HEIGHT = 20,
    ROW_PLANE_BYTES = ((LIST_WIDTH + 15) / 16 * 2) * ROW_HEIGHT,
    ROW_BYTES = ROW_PLANE_BYTES * DEPTH,
    SCROLL_X = 309, GENRE_X = 146, YEAR_X = 222, DISKS_X = 267,
    PLAY_X = 244, PLAY_Y = 230, PLAY_WIDTH = 68, PLAY_HEIGHT = 20
};
#ifndef ALF_GOTEK_LAUNCHER
static const int tab_edges[5] = {8, 62, 137, 212, 312};
#endif
static const UWORD palette[1 << DEPTH] = {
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
    int detail = selected ? INK : MUTED;
    label(x + 9, y + 13, selected ? INK : WHITE, alf_games[id].title);
#ifdef ALF_GOTEK_GAMES
    label(x + 199, y + 13, detail, alf_game_targets[id].name);
#else
    label(x + GENRE_X - LIST_X, y + 13, detail, alf_games[id].genre);
    label(x + YEAR_X - LIST_X, y + 13, detail, alf_games[id].year);
    number(x + DISKS_X - LIST_X, y + 13, detail, alf_games[id].disks);
#endif
}
/* Cache both selection colours for small catalogs in blitter-visible Chip
 * RAM. Larger catalogs paint rows directly to keep memory use bounded. */
static void init_rows(void)
{
    struct RastPort tile_port;
    struct RastPort *screen_port = rp;
    unsigned int game, selected;
    if (!alf_game_count || alf_game_count > 8)
        return;
    row_tiles = AllocMem(alf_game_count * 2 * ROW_BYTES, MEMF_CHIP | MEMF_CLEAR);
    if (!row_tiles) return;
    InitBitMap(&row_bitmap, DEPTH, LIST_WIDTH, ROW_HEIGHT);
    InitRastPort(&tile_port);
    tile_port.BitMap = &row_bitmap;
    SetFont(&tile_port, screen_port->Font);
    SetDrMd(&tile_port, JAM1);
    rp = &tile_port;
    for (game = 0; game < alf_game_count; game++) {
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
    if (alf_games[id].favourite) label(290, y + 13, selected ? INK : GOLD, "*");
}
static void draw_list(int restore)
{
    int row;
    if (restore || !ui.count || !displayed.count) {
        box(LIST_X, 69, 304, 150, INK);
        label(LIST_X, 78, MUTED, "GAMES");
#ifdef ALF_GOTEK_GAMES
        label(LIST_X + 199, 78, MUTED, "DISK IMAGE");
#else
        label(GENRE_X, 78, MUTED, "GENRE");
        label(YEAR_X, 78, MUTED, "YEAR");
        label(DISKS_X, 78, MUTED, "DISKS");
#endif
    } else if (ui.count != displayed.count) {
        box(45, 69, 18, 12, INK);
    }
    if (restore || !ui.count || ui.count != displayed.count)
        number(45, 78, MUTED, ui.count);
    for (row = 0; row < ALF_VISIBLE_ROWS && row + ui.first < ui.count; row++)
        draw_row(row);
    if (!restore && ui.count && displayed.count && row < ALF_VISIBLE_ROWS)
        box(LIST_X, LIST_Y + row * ROW_STEP, LIST_WIDTH, (ALF_VISIBLE_ROWS - row) * ROW_STEP, INK);
    if (ui.count > ALF_VISIBLE_ROWS) {
        int height = ROW_STEP * ALF_VISIBLE_ROWS - 2;
        int thumb = height * ALF_VISIBLE_ROWS / ui.count;
        int offset = (height - thumb) * ui.first / (ui.count - ALF_VISIBLE_ROWS);
        box(SCROLL_X, LIST_Y, 2, height, RULE);
        box(SCROLL_X, LIST_Y + offset, 2, thumb, MINT);
    } else if (displayed.count > ALF_VISIBLE_ROWS) {
        box(SCROLL_X, LIST_Y, 2, ROW_STEP * ALF_VISIBLE_ROWS - 2, INK);
    }
    if (!ui.count) {
#ifdef ALF_USB_CATALOG
        label(16, 110, GOLD, "COULD NOT LOAD CATALOG");
        label(16, 129, WHITE, catalog_error);
        label(16, 148, MUTED, "CHECK " ALF_CATALOG_NAME " AND RESET");
#else
        label(16, 110, WHITE, "NO FAVOURITES");
        label(16, 129, MUTED, "ADD WITH F IN ALL");
#endif
    }
}
static void draw_play(void)
{
    int available = ui.count != 0;
    box(PLAY_X, PLAY_Y, PLAY_WIDTH, PLAY_HEIGHT, available ? MINT : PANEL);
    label(PLAY_X + 19, PLAY_Y + 13, available ? INK : MUTED, "PLAY >");
}
#ifndef ALF_GOTEK_LAUNCHER
static void draw_tab(int index)
{
    static const char *names[] = {"ALL", "ACTION", "RACING", "FAVS"};
    int x = tab_edges[index];
    int selected = ui.filter == index;
    box(x, TAB_Y, tab_edges[index + 1] - x - 4, TAB_HEIGHT, selected ? MINT : PANEL);
    label(x + 7, TAB_Y + 12, selected ? INK : MUTED, names[index]);
}
#endif
static void draw_dialog(unsigned char game)
{
    box(34, 88, 252, 104, MINT);
    box(36, 90, 248, 100, PANEL);
#ifdef ALF_GOTEK_LAUNCHER
    if (launch_needs_restore) {
        label(48, 110, GOLD, "RESTORE A.L.F.");
        label(48, 137, WHITE, "CHOOSE LOAD STARTUP ON GOTEK");
        label(48, 156, MUTED, "OR MOUNT THE ALF DISK");
        label(48, 179, HIGHLIGHT, "ENTER / ESC TO RETURN");
    } else if (launch_error) {
        label(48, 110, GOLD, "COULD NOT LAUNCH");
        label(48, 137, WHITE, launch_error);
        label(48, 179, HIGHLIGHT, "ENTER / ESC TO RETURN");
    } else {
#ifdef ALF_GOTEK_GAMES
        label(48, 110, MINT, "STARTING GAME");
#else
        label(48, 110, MINT, "STARTING " ALF_SWAP_TARGET);
#endif
        label(48, 137, WHITE, alf_games[game].title);
        label(48, 162, MUTED, "READING GOTEK. PLEASE WAIT.");
    }
#else
    label(48, 110, GOLD, "SIMULATED LAUNCH");
    label(48, 133, WHITE, alf_games[game].title);
    label(48, 151, MUTED, "NO DISK WAS LOADED");
    box(48, 161, 224, 1, RULE);
    label(48, 179, HIGHLIGHT, "ENTER / ESC TO RETURN");
#endif
}
#ifdef ALF_GOTEK_LAUNCHER
static void launch_from_menu(unsigned char game)
{
    struct alf_da_status status;
    enum remount_result remount;
    enum swap_result swap;
    enum probe_result probe;
    const struct alf_launch_target *target = 0;
#ifdef ALF_GOTEK_GAMES
    target = &alf_game_targets[game];
#endif
    launch_error = 0;
    launch_needs_restore = 0;
    draw_dialog(game);
    WaitBlit();
    probe = alf_probe_df0(launcher_disk, &status, &remount, &swap, target);
    /* ACK means the command was queued. Only the independent media check
     * makes it safe to reboot into the selected game. */
    if (probe == PROBE_OK && swap == SWAP_ACK && remount == REMOUNT_OK) {
        box(48, 154, 224, 18, PANEL);
        label(48, 162, MINT, "DISK READY. RESTARTING AMIGA.");
        WaitBlit();
        alf_reboot_after_mount();
    }
#ifdef ALF_UI_SMOKE
    launch_result = (ULONG)swap << 16 | (ULONG)remount << 8 | (ULONG)probe;
#endif
    launch_needs_restore = probe == PROBE_RESTORE_LAUNCHER;
    if (probe == PROBE_TIMEOUT || probe == PROBE_NO_STATUS)
        launch_error = "FLASHFLOPPY DID NOT REPLY";
    else if (probe != PROBE_OK)
        launch_error = "COULD NOT PROBE DF0";
    else if (swap != SWAP_ACK)
        launch_error = "COULD NOT SELECT DISK";
    else if (remount == REMOUNT_WRONG_DISK)
        launch_error = "MOUNTED DISK DOES NOT MATCH";
    else
        launch_error = "COULD NOT READ DISK";
    draw_dialog(game);
}
#endif

#ifdef ALF_GOTEK_GAMES
static void draw_game_hint(void)
{
    unsigned char game = alf_ui_game(&ui);
    box(8, 226, 228, 13, INK);
    if (game != ALF_NO_GAME && alf_games[game].disks > 1) {
        number(8, 236, WHITE, alf_games[game].disks);
        label(25, 236, WHITE, "DISKS / SWAP ON GOTEK");
    } else {
        label(8, 236, WHITE, "ARROWS MOVE");
    }
}
#endif

#ifdef ALF_USB_CATALOG
static void draw_duration(int x, const char *name, ULONG frames)
{
    ULONG cents = (frames * 100 + catalog_timer_hz / 2) / catalog_timer_hz;
    char text[13], *end = text + sizeof(text);
    *--end = 0;
    *--end = 's';
    *--end = '0' + cents % 10;
    cents /= 10;
    *--end = '0' + cents % 10;
    cents /= 10;
    *--end = '.';
    do {
        *--end = '0' + cents % 10;
        cents /= 10;
    } while (cents);
    label(x, 52, MUTED, name);
    label(x, 64, MINT, end);
}

static void draw_catalog_timing(void)
{
    if (!catalog_timer_hz) {
        label(8, 56, MUTED, "TIMING UNAVAILABLE");
        return;
    }
    draw_duration(8, "TO 255", catalog_timing.seek_in);
    draw_duration(84, "DA READ", catalog_timing.direct_access);
    draw_duration(160, "TO 0", catalog_timing.seek_out);
    draw_duration(236, "TOTAL", catalog_timing.total);
}
#endif

static void draw_static(void)
{
    box(0, 0, 320, 256, INK);
    logo();
#ifdef ALF_GOTEK_LAUNCHER
#ifdef ALF_GOTEK_GAMES
    label(106, 22, WHITE, "AMIGA GAME LIBRARY");
#else
    label(106, 22, WHITE, "GOTEK LAUNCH TEST");
#endif
#else
    label(106, 22, WHITE, "AMIGA GAME LIBRARY");
#endif
    box(8, 39, 304, 1, RULE);
#ifdef ALF_USB_CATALOG
    draw_catalog_timing();
#endif
#ifndef ALF_GOTEK_LAUNCHER
    for (int i = 0; i < 4; i++) draw_tab(i);
#endif
    draw_list(1);
    box(8, 224, 304, 1, RULE);
#ifdef ALF_GOTEK_LAUNCHER
#ifdef ALF_GOTEK_GAMES
    draw_game_hint();
#else
    label(8, 236, WHITE, "TARGET " ALF_SWAP_TARGET);
#endif
    label(8, 249, GOLD, "ENTER / FIRE / CLICK PLAY");
#else
    label(8, 236, WHITE, "ARROWS MOVE / FILTER");
    label(8, 249, GOLD, "F FAVOURITE   ENTER PLAY");
#endif
    draw_play();
}
#ifndef ALF_GOTEK_LAUNCHER
static unsigned int favourites(void)
{
    unsigned int mask = 0;
    int i;
    for (i = 0; i < alf_game_count; i++) {
        if (alf_games[i].favourite) mask |= 1u << i;
    }
    return mask;
}
#endif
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
/* Compare with the last displayed model. A selection move repaints only
 * the old/new rows; scrolling or closing a dialog restores the list.
 * Snapshot after drawing so the next input can calculate its own changes. */
static void redraw(void)
{
    unsigned char game = alf_ui_game(&ui);
#ifndef ALF_GOTEK_LAUNCHER
    unsigned int current_favourites = favourites();
    unsigned int changed_favourites = current_favourites ^ displayed_favourites;
#endif
    int uncovered = displayed.modal && !ui.modal;
    int row;

#ifndef ALF_GOTEK_LAUNCHER
    if (ui.filter != displayed.filter) {
        draw_tab(displayed.filter);
        draw_tab(ui.filter);
    }
#endif
    if (uncovered || list_changed()) {
        draw_list(uncovered);
    } else {
        for (row = 0; row < ALF_VISIBLE_ROWS && row + ui.first < ui.count; row++) {
            unsigned char index = row + ui.first;
            if ((index == ui.selected) != (index == displayed.selected))
                draw_row(row);
#ifndef ALF_GOTEK_LAUNCHER
            else if (changed_favourites & (1u << ui.ids[index]))
                draw_row(row);
#endif
        }
    }
    if ((!ui.count) != (!displayed.count)) draw_play();
#ifdef ALF_GOTEK_GAMES
    if (game != alf_ui_game(&displayed)) draw_game_hint();
#endif
#ifdef ALF_GOTEK_LAUNCHER
    if (ui.modal && !displayed.modal && game != ALF_NO_GAME) launch_from_menu(game);
#else
    if (ui.modal && game != ALF_NO_GAME) draw_dialog(game);
#endif
    CopyMem(&ui, &displayed, sizeof(displayed));
#ifndef ALF_GOTEK_LAUNCHER
    displayed_favourites = current_favourites;
#endif
}
static int rawkey(UWORD code)
{
    if (code & 0x80) return 0;
    switch (code) {
    case 0x4c: return alf_ui_action(&ui, ALF_UP);
    case 0x4d: return alf_ui_action(&ui, ALF_DOWN);
#ifndef ALF_GOTEK_LAUNCHER
    case 0x4f: return alf_ui_action(&ui, ALF_PREV_FILTER);
    case 0x4e: return alf_ui_action(&ui, ALF_NEXT_FILTER);
    case 0x23: return alf_ui_action(&ui, ALF_FAVOURITE);
#endif
    case 0x44: case 0x43: case 0x40: return alf_ui_action(&ui, ALF_PLAY);
    case 0x45: return alf_ui_action(&ui, ALF_BACK);
    default: return 0;
    }
}
static int mouse(int x, int y)
{
    if (ui.modal) return alf_ui_action(&ui, ALF_BACK);
#ifndef ALF_GOTEK_LAUNCHER
    for (int tab = 0; tab < 4; tab++) {
        int left = tab_edges[tab];
        if (inside(x, y, left, TAB_Y, tab_edges[tab + 1] - left - 4, TAB_HEIGHT)) {
            if (ui.filter == tab) return 0;
            while (ui.filter != tab) alf_ui_action(&ui, ALF_NEXT_FILTER);
            return 1;
        }
    }
#endif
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
extern void alf_smoke_break(struct BitMap *bitmap, ULONG value);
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
    ULONG elapsed;
    WaitBlit();
    elapsed = scanlines() - start;
    WaitTOF();
    WaitTOF();
    /* Exec must deliver the VBlank signal to the launcher task. */
    if (!vblank.mask || !(SetSignal(0, vblank.mask) & vblank.mask))
        elapsed = ~0UL;
    alf_smoke_break(rp->BitMap, elapsed);
}
#endif
#ifdef ALF_USB_CATALOG
static void load_usb_catalog(struct IOStdReq *boot_io)
{
    size_t length = 0;
    const char *text = catalog_text;
    enum alf_catalog_read_result result;
    int count, i;
#ifdef ALF_CATALOG_SPEED_TEST
    ULONG probe_start;
#endif

    box(0, 0, 320, 256, INK);
    logo();
    label(106, 22, WHITE, "AMIGA GAME LIBRARY");
    label(8, 77, MINT, "READING " ALF_CATALOG_NAME " FROM USB");
    WaitBlit();
#ifdef ALF_CATALOG_SPEED_TEST
    probe_start = scanlines();
#endif
    if (vblank.mask)
        catalog_timer_hz = SysBase->VBlankFrequency;
    result = alf_df0_read_catalog(boot_io, catalog_text, sizeof(catalog_text), &length,
                                 catalog_timer_hz ? &vblank.frames : 0, &catalog_timing);
#ifdef ALF_CATALOG_SPEED_TEST
    catalog_probe_scanlines = scanlines() - probe_start;
    alf_smoke_break(rp->BitMap, catalog_probe_scanlines);
#endif
#ifdef ALF_UI_SMOKE
    if (result == ALF_CATALOG_NOT_READ) {
#ifdef ALF_CATALOG_SPEED_TEST
#include "alf_catalog_smoke.inc"
#else
        static const char fixture[] = "ALF1\nDemo One|ONE|ONE.ADF|1|01234567\n"
                                      "Demo Two|TWO|DISK1.ADF|2|fedcba98\n";
#endif
        result = ALF_CATALOG_READ;
        text = fixture;
        length = sizeof(fixture) - 1;
    }
#endif
    switch (result) {
    case ALF_CATALOG_READ: break;
    case ALF_CATALOG_NOT_READ: catalog_error = "FLASHFLOPPY DID NOT REPLY"; return;
    case ALF_CATALOG_MISSING: catalog_error = ALF_CATALOG_NAME " MISSING FROM USB ROOT"; return;
    case ALF_CATALOG_SIZE: catalog_error = ALF_CATALOG_NAME " IS EMPTY OR TOO LARGE"; return;
    case ALF_CATALOG_SCAN_LIMIT: catalog_error = "USB ROOT SEARCH LIMIT REACHED"; return;
    case ALF_CATALOG_FAT: catalog_error = "FAT32 USB VOLUME COULD NOT BE READ"; return;
    default: catalog_error = "USB READ FAILED"; return;
    }
    count = alf_catalog_parse(text, length, catalog_games, ALF_GAME_COUNT);
    if (count < 0) {
        catalog_error = "INVALID " ALF_CATALOG_NAME;
        return;
    }
    for (i = 0; i < count; i++) {
        if (!catalog_games[i].sample_sector) {
            catalog_error = "REBUILD " ALF_CATALOG_NAME " WITH NEW TOOL";
            return;
        }
    }
    for (i = 0; i < count; i++) {
        struct alf_catalog_game *entry = &catalog_games[i];
        alf_games[i].title = entry->title;
        alf_games[i].disks = entry->disks;
        alf_game_targets[i].name = entry->image;
        alf_game_targets[i].folder = entry->folder[0] ? entry->folder : 0;
        alf_game_targets[i].cylinder_crc = entry->crc;
        alf_game_targets[i].sample_sector = entry->sample_sector;
        alf_game_targets[i].sample_crc = entry->sample_crc;
    }
    alf_game_count = count;
}
#endif

#ifdef ALF_GOTEK_LAUNCHER
void ui_main(struct IOStdReq *boot_io)
#else
void ui_main(void)
#endif
{
    struct IntuiMessage *message;
    struct TextFont *compact;
    ULONG input_mask;
#ifdef ALF_UI_SMOKE
    ULONG start;
#endif
    unsigned int previous = 0, held = 0;
#ifdef ALF_GOTEK_LAUNCHER
    launcher_disk = boot_io;
#endif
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
    LoadRGB4(&screen->ViewPort, palette, 1 << DEPTH);
#ifdef ALF_USB_CATALOG
    load_usb_catalog(boot_io);
#endif
    alf_ui_init(&ui);
    CopyMem(&ui, &displayed, sizeof(displayed));
#ifndef ALF_GOTEK_LAUNCHER
    displayed_favourites = favourites();
#endif
#ifdef ALF_UI_SMOKE
    WaitTOF();
    start = scanlines();
#endif
    init_rows();
    draw_static();
#ifdef ALF_UI_SMOKE
    /* Test-only scripted calls use the same input adapters and renderer.
     * Break after completed frames so the host can read actual chip planes. */
    {
#ifdef ALF_CATALOG_SPEED_TEST
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        rawkey(0x4d); redraw();
        capture_frame(start);
        for (int step = 1; step < ALF_VISIBLE_ROWS - 1; step++) {
            rawkey(0x4d); redraw();
        }
        WaitTOF();
        start = scanlines();
        rawkey(0x4d); redraw();
        capture_frame(start);
        /* Scroll forward, then move the selection up within the viewport. */
        const int middle = alf_game_count - 1 < 18 ? alf_game_count - 1 : 18;
        for (int step = ALF_VISIBLE_ROWS; step < middle; step++) {
            rawkey(0x4d); redraw();
        }
        WaitTOF();
        start = scanlines();
        for (int step = 0; step < 3; step++) {
            rawkey(0x4c); redraw();
        }
        capture_frame(start);
        for (int step = middle - 3; step < alf_game_count - 2; step++) {
            rawkey(0x4d); redraw();
        }
        WaitTOF();
        start = scanlines();
        rawkey(0x4d); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        rawkey(0x44); redraw();
        capture_frame(start);
        alf_smoke_break(rp->BitMap, launch_result);
        start = scanlines();
        rawkey(0x45); redraw();
        capture_frame(start);
#else
#ifdef ALF_GOTEK_GAMES
        rawkey(0x4d); redraw();
#endif
        capture_frame(start);
#ifdef ALF_GOTEK_LAUNCHER
        rawkey(0x44); redraw();
        WaitBlit();
        WaitTOF();
        alf_smoke_break(rp->BitMap, launch_result);
        start = scanlines();
        rawkey(0x45); redraw();
        capture_frame(start);
#else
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
#endif
#endif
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
#ifndef ALF_GOTEK_LAUNCHER
                else if (!held && (state & 4)) dirty |= alf_ui_action(&ui, ALF_PREV_FILTER);
                else if (!held && (state & 8)) dirty |= alf_ui_action(&ui, ALF_NEXT_FILTER);
#endif
                if (!held && (state & 16)) dirty |= alf_ui_action(&ui, ALF_PLAY);
            }
            if (state && held < 1000) held++;
            previous = state;
        }
        if (dirty) redraw();
    }
}
