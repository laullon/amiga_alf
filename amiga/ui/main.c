/* Native, no-Workbench launcher UI. Uses V34-era Intuition/graphics calls. */
#include <exec/types.h>
#include <devices/inputevent.h>
#if defined(ALF_UI_SMOKE) && defined(ALF_EMULATOR) && !defined(ALF_EMULATOR_PROBE) && !defined(ALF_ADF_CACHE_BENCHMARK)
#include <devices/input.h>
#endif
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
#include "keyboard.h"
#include "splash.h"
#include "alf_profile.h"
#include "alf_packed.h"
#include "alf_preferences.h"
#include "favourites_worker.h"
#include "../flashfloppy/cache_disk.h"
#ifdef ALF_ADF_CACHE_BENCHMARK
#include "../tests/adf_cache_benchmark.h"
#endif
static uint32_t profile_clock(void);
static int diagnostic_key(UWORD code);
static unsigned int diagnostic_page;
#if defined(ALF_UI_SMOKE) && !defined(ALF_EMULATOR_PROBE) && !defined(ALF_ADF_CACHE_BENCHMARK)
static struct {
    uint32_t magic, failure, categories, pan_first, last_filter, startup_favourite,
        startup_generation, saved_generation, save_lines, pending, first_favourite, second_favourite,
        background_moves, max_move_lines, keyboard_checks, letter_game, random_game, input_delivery, cursor_delivery, cursor_events[6];
} feature_report={.magic=0x41465531};
#endif

#include "../flashfloppy/transport.h"
static struct alf_launch_target alf_game_targets[ALF_GAME_COUNT];
/* Allocate catalog records separately: a full library must not become one
 * oversized boot-loader BSS hunk or require a second full text buffer. */
static struct alf_catalog_game *catalog_games;
static const char *catalog_error;
static int rebuild_requested;
#if !defined(ALF_EMULATOR) || defined(ALF_EMULATOR_PROBE)
static struct IOStdReq *launcher_disk;
#endif
static struct alf_preferences *preferences;
static int preferences_failed, displayed_preference_notice;
static uint32_t last_user_frame, saved_at;
static uint32_t random_state, keyboard_cursor;
static struct alf_preferences_job preferences_job;
static int preferences_busy;
static void poll_favourites(void);
static void save_favourites(int all);
#if !defined(ALF_EMULATOR) || defined(ALF_EMULATOR_PROBE)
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
static ULONG row_tiles_bytes;
static struct alf_ui displayed;
static unsigned char displayed_favourites[ALF_GAME_COUNT];
struct TextFont *alf_open_compact_font(void);
static struct alf_ui ui;
enum pen { INK, PANEL, RULE, MUTED, ACCENT, PINK, WHITE, GOLD };
enum {
    DEPTH = 3, TAB_Y = ALF_BANNER_HEIGHT, TAB_HEIGHT = 19,
    ALL_X = 6, ALL_WIDTH = 36, FAVS_X = 43, FAVS_WIDTH = 40,
    PAN_WIDTH = 14, PAN_LEFT = ALF_TAB_BEGIN - PAN_WIDTH, PAN_RIGHT = ALF_TAB_END,
    HEADER_Y = TAB_Y + TAB_HEIGHT, LIST_X = 8, LIST_Y = HEADER_Y + 17, LIST_WIDTH = 300,
    ROW_STEP = 14, ROW_HEIGHT = ROW_STEP - 1,
    ROW_PLANE_BYTES = ((LIST_WIDTH + 15) / 16 * 2) * ROW_HEIGHT,
    ROW_BYTES = ROW_PLANE_BYTES * DEPTH,
    SCROLL_X = 311, GENRE_X = 166, YEAR_X = 230, DISKS_X = 263, STAR_X = 294,
    LIST_AREA_WIDTH = SCROLL_X + 2 - LIST_X,
    /* Centre the six-pixel text in the last twelve scanlines. Both the
     * shortcuts and the save status use three pixels of padding per side. */
    FOOTER_Y = LIST_Y + ROW_STEP * ALF_VISIBLE_ROWS + 1,
    HINT_Y = FOOTER_Y + 9
};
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
static void number(int x, int y, int color, unsigned int n)
{
    char text[11];
    unsigned int at = sizeof(text) - 1;
    text[at] = 0;
    do { text[--at] = '0' + n % 10; n /= 10; } while (n && at);
    label(x, y, color, text + at);
}
static int inside(int x, int y, int left, int top, int width, int height)
{
    return x >= left && x < left + width && y >= top && y < top + height;
}
/* A star is one small font blit, including on the direct-painted path. */
static void star(int x, int y, int pen)
{
    label(x+1, y+5, pen, "*");
}
static void triangle(int x, int y, int pen)
{
    for (int i = 0; i < 4; i++) box(x+i,y+i,1,7-2*i,pen);
}
static void set_planes(struct BitMap *bitmap, UBYTE *pixels, unsigned int plane_bytes)
{
    unsigned int plane;
    for (plane = 0; plane < DEPTH; plane++)
        bitmap->Planes[plane] = pixels + plane * plane_bytes;
}
static void paint_row(uint16_t id, int selected, int x, int y)
{
    box(x, y, LIST_WIDTH, ROW_HEIGHT, selected ? ACCENT : INK);
    if (selected) {
        triangle(x+3, y+3, INK);
        box(x, y, LIST_WIDTH, 1, WHITE);
    }
    /* Tile and screen share one layout. Leave 23 cells for the longest
     * title, nine for the genre and space for two-digit disk counts. */
    const struct alf_game *game = &alf_games[id];
    int detail = selected ? PANEL : MUTED;
    label(x+10, y+9, selected ? INK : WHITE, game->title);
    label(x+GENRE_X-LIST_X, y+9, detail, game->genre);
    label(x+YEAR_X-LIST_X, y+9, detail, game->year);
    number(x+DISKS_X-LIST_X+(game->disks < 10 ? 12 : 9), y+9, detail, game->disks);
}
/* Cache both selection colours for small catalogs in blitter-visible Chip
 * RAM. Larger catalogs paint rows directly to keep memory use bounded. */
static void init_rows(void)
{
    struct RastPort tile_port;
    struct RastPort *screen_port = rp;
    unsigned int game, selected;
    if (row_tiles) { FreeMem(row_tiles,row_tiles_bytes);row_tiles=0;row_tiles_bytes=0; }
    if (!alf_game_count || alf_game_count > 8)
        return;
    row_tiles = AllocMem(alf_game_count * 2 * ROW_BYTES, MEMF_CHIP | MEMF_CLEAR);
    if (!row_tiles) return;
    row_tiles_bytes=alf_game_count*2*ROW_BYTES;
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
    uint16_t index = row + ui.first, id = ui.ids[index];
    int y = LIST_Y + row * ROW_STEP;
    int selected = ui.selected == index;
    if (row_tiles) {
        WaitBlit();
        set_planes(&row_bitmap, row_tiles + (id * 2 + selected) * ROW_BYTES, ROW_PLANE_BYTES);
        BltBitMapRastPort(&row_bitmap, 0, 0, rp, LIST_X, y, LIST_WIDTH, ROW_HEIGHT, 0xc0);
    } else {
        paint_row(id, selected, LIST_X, y);
    }
    if (alf_games[id].favourite) star(STAR_X+3, y+3, selected ? INK : GOLD);
}
static void draw_list(int restore)
{
    if (restore || ui.count != displayed.count) {
        box(LIST_X, HEADER_Y, LIST_AREA_WIDTH, LIST_Y-HEADER_Y, INK);
        label(LIST_X+10, LIST_Y-6, ACCENT, "GAMES");
        number(LIST_X+46, LIST_Y-6, WHITE, ui.count);
        label(GENRE_X, LIST_Y-6, ACCENT, "GENRE");
        label(YEAR_X, LIST_Y-6, ACCENT, "YEAR");
        label(DISKS_X, LIST_Y-6, ACCENT, "DISKS");
        star(STAR_X+3, LIST_Y-11, GOLD);
    }
    if (!ui.count || !displayed.count || restore)
        box(LIST_X, LIST_Y, LIST_AREA_WIDTH, ROW_STEP*ALF_VISIBLE_ROWS, INK);
    int row;
    for (row = 0; row < ALF_VISIBLE_ROWS && row + ui.first < ui.count; row++)
        draw_row(row);
    if (!restore && ui.count && displayed.count && row < ALF_VISIBLE_ROWS)
        box(LIST_X, LIST_Y + row * ROW_STEP, LIST_WIDTH, (ALF_VISIBLE_ROWS - row) * ROW_STEP, INK);
    int height = ROW_STEP * ALF_VISIBLE_ROWS - 1;
    if (ui.count > ALF_VISIBLE_ROWS) {
        int thumb = height * ALF_VISIBLE_ROWS / ui.count;
        if (thumb < 3) thumb = 3;
        int offset = (height - thumb) * ui.first / (ui.count - ALF_VISIBLE_ROWS);
        box(SCROLL_X, LIST_Y, 2, height, RULE);
        box(SCROLL_X, LIST_Y + offset, 2, thumb, PINK);
    } else if (displayed.count > ALF_VISIBLE_ROWS) {
        box(SCROLL_X, LIST_Y, 2, height, INK);
    }
    if (!ui.count) {
        if (catalog_error) {
            label(96, LIST_Y+34, PINK, "COULD NOT LOAD CATALOG");
            label(96, LIST_Y+54, WHITE, catalog_error);
            label(96, LIST_Y+74, MUTED, "CHECK " ALF_CATALOG_NAME " AND RESET");
        } else {
            label(96, LIST_Y+46, WHITE, ui.filter == ALF_FILTER_FAVS ? "NO FAVOURITES" : "NO GAMES IN CATEGORY");
            label(96, LIST_Y+64, MUTED, ui.filter == ALF_FILTER_FAVS ? "ADD WITH SPACE IN ALL" : "CHOOSE ALL TO SEE YOUR GAMES");
        }
    }
}

static void draw_tab(uint16_t filter, int x, int width)
{
    int selected = filter == ui.filter;
    int pen = selected ? INK : WHITE;
    int tx = x + 4;
    if (selected) box(x, TAB_Y+2, width, TAB_HEIGHT-4, PINK);
    if (filter == ALF_FILTER_ALL) {
        for (int i=0; i<4; i++) box(tx+4*(i&1), TAB_Y+6+4*(i/2), 3, 3, pen);
        tx += 10;
    } else if (filter == ALF_FILTER_FAVS) {
        star(tx-1, TAB_Y+7, selected ? INK : GOLD);
        tx += 9;
    }
    label(tx, TAB_Y+12, pen, alf_ui_filter_name(filter));
}
static void draw_tabs(void)
{
    struct alf_tabs tabs;
    alf_ui_tabs(&ui, &tabs);
    box(0, TAB_Y, 320, TAB_HEIGHT, PANEL);
    draw_tab(ALF_FILTER_ALL, ALL_X, ALL_WIDTH);
    draw_tab(ALF_FILTER_FAVS, FAVS_X, FAVS_WIDTH);
    for (int i=0; i<4; i++)
        box(PAN_LEFT+5+i, TAB_Y+9-i, 1, 1+2*i, tabs.left ? PINK : RULE);
    for (unsigned int i=0; i<tabs.count; i++) {
        const struct alf_tab *tab = &tabs.items[i];
        draw_tab(tab->filter, tab->x, tab->width);
    }
    triangle(PAN_RIGHT+5, TAB_Y+6, tabs.right ? PINK : RULE);
}
static int preference_notice(void)
{
    if (preferences_failed) return 3;
    if (preferences && (preferences_busy || alf_preferences_pending(preferences))) return 1;
    /* Let a completed write give the shortcuts back after three seconds.
     * Keep an error visible until the user reloads the library. */
    return saved_at && profile_clock()-saved_at < 150u ? 2 : 0;
}
static void favourite_notice(void)
{
    int notice = preference_notice();
    box(8, HINT_Y-6, 120, 8, INK);
    if (notice) {
        label(8, HINT_Y, notice == 3 ? PINK : GOLD,
              notice == 3 ? "FAVS NOT SAVED" : notice == 1 ? "SAVING FAVOURITES..." :
              "FAVOURITES SAVED");
    } else {
        label(8, HINT_Y, ACCENT, "A-Z");
        label(31, HINT_Y, MUTED, "JUMP");
        label(66, HINT_Y, ACCENT, "F1");
        label(83, HINT_Y, MUTED, "FAVS");
    }
}
static void load_favourites(struct IOStdReq *boot_io)
{
    if (!preferences) {
        preferences=AllocMem(sizeof(*preferences),MEMF_PUBLIC);
        if (!preferences) { preferences_failed=1;return; }
        struct alf_cache_disk disk;struct alf_cache_io io;
        if (alf_cache_disk_open(&disk,boot_io,0)) {
            alf_preferences_init(preferences);preferences->blocked=1;preferences_failed=1;
        } else {
            alf_cache_disk_io(&disk,&io);
            preferences_failed=alf_preferences_load(preferences,&io)!=0;
            alf_cache_disk_close(&disk);
        }
    }
    /* No overrides means no per-game identity hashing on the common first
     * boot. Keep a pending in-memory set after an unsuccessful save. */
    if (preferences->root<0 && !alf_preferences_pending(preferences)) return;
    for (uint16_t i=0;i<alf_game_count;i++) {
        unsigned int favourite;
        if (alf_preferences_get(preferences,catalog_games[i].folder,catalog_games[i].image,&favourite))
            alf_games[i].favourite=(unsigned char)favourite;
    }
}
static int action(enum alf_action choice)
{
    uint16_t game=alf_ui_game(&ui);
    int toggling=choice==ALF_FAVOURITE && !ui.modal && game!=ALF_NO_GAME;
    int changed=alf_ui_action(&ui,choice);
    if (changed && toggling) {
        if (!preferences || alf_preferences_set(preferences,catalog_games[game].folder,
                catalog_games[game].image,alf_games[game].favourite)<0) preferences_failed=1;
        last_user_frame=profile_clock();
    }
    return changed;
}
static void draw_dialog(uint16_t game)
{
    /* Keep the overlay within the game area for exact list-only recovery. */
    box(LIST_X, LIST_Y, LIST_AREA_WIDTH, ROW_STEP*ALF_VISIBLE_ROWS, INK);
    box(52, LIST_Y+5, 216, 102, RULE);
    box(53, LIST_Y+6, 214, 100, PANEL);
    box(53, LIST_Y+6, 214, 2, PINK);
    box(53, LIST_Y+8, 59, 2, ACCENT);
#if defined(ALF_EMULATOR) && !defined(ALF_EMULATOR_PROBE)
    label(63, LIST_Y+23, PINK, "SIMULATED LAUNCH");
    label(63, LIST_Y+46, WHITE, alf_games[game].title);
    label(63, LIST_Y+64, MUTED, "NO DISK WAS LOADED");
    box(63, LIST_Y+74, 192, 1, RULE);
    label(63, LIST_Y+92, ACCENT, "ENTER / ESC TO RETURN");
#else
    if (launch_needs_restore) {
        label(63, LIST_Y+23, PINK, "RESTORE A.L.F.");
        label(63, LIST_Y+50, WHITE, "CHOOSE LOAD STARTUP ON GOTEK");
        label(63, LIST_Y+69, MUTED, "OR MOUNT THE ALF DISK");
        label(63, LIST_Y+92, ACCENT, "ENTER / ESC TO RETURN");
    } else if (launch_error) {
        label(63, LIST_Y+23, PINK, "COULD NOT LAUNCH");
        label(63, LIST_Y+50, WHITE, launch_error);
        label(63, LIST_Y+92, ACCENT, "ENTER / ESC TO RETURN");
    } else {
        label(63, LIST_Y+23, ACCENT, "STARTING GAME");
        label(63, LIST_Y+50, WHITE, alf_games[game].title);
        label(63, LIST_Y+75, MUTED, "READING GOTEK. PLEASE WAIT.");
    }
#endif
}

#if !defined(ALF_EMULATOR) || defined(ALF_EMULATOR_PROBE)
static void launch_from_menu(uint16_t game)
{
    struct alf_da_status status;
    enum remount_result remount;
    enum swap_result swap;
    enum probe_result probe;
    const struct alf_launch_target *target = 0;
    target = &alf_game_targets[game];
    launch_error = 0;
    launch_needs_restore = 0;
    draw_dialog(game);
    WaitBlit();
    save_favourites(1); /* Flush while the launcher is still mounted. */
    alf_profile_begin(profile_clock, 1);
    probe = alf_probe_df0(launcher_disk, &status, &remount, &swap, target);
    alf_profile_end();
    /* ACK means the command was queued. Only the independent media check
     * makes it safe to reboot into the selected game. */
    if (probe == PROBE_OK && swap == SWAP_ACK && remount == REMOUNT_OK) {
        box(63, LIST_Y+67, 192, 18, PANEL);
        label(63, LIST_Y+75, ACCENT, "DISK READY. RESTARTING AMIGA.");
        WaitBlit();
        alf_reboot_after_mount();
    }
    launch_needs_restore = probe == PROBE_RESTORE_LAUNCHER;
#ifdef ALF_UI_SMOKE
    launch_result = (ULONG)swap << 16 | (ULONG)remount << 8 | (ULONG)probe;
#endif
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
static void draw_static(void)
{
    box(0,0,320,256,INK);
    alf_draw_banner(screen);
    label(30, TAB_Y-14, WHITE, "AMIGA GAME LIBRARY");
    box(0, TAB_Y-2, 320, 1, PINK);
    box(0, TAB_Y-1, 320, 1, RULE);
    draw_tabs();
    draw_list(1);
    box(8, FOOTER_Y, 304, 1, RULE);
    favourite_notice();
    label(128, HINT_Y, ACCENT, "SPACE");
    label(163, HINT_Y, MUTED, "STAR");
    label(197, HINT_Y, ACCENT, "AMIGA");
    label(232, HINT_Y, MUTED, "RND");
    label(260, HINT_Y, ACCENT, "ENTER");
    label(295, HINT_Y, MUTED, "RUN");
}
/* Development report: F10 cycles timings/counters/menu; Escape closes.
 * These are exclusive elapsed PAL ticks, including preemption. The last
 * launch replaces the startup report. No logging or file writes during I/O. */
static void elapsed_label(int x, int y, uint32_t ticks)
{
    number(x, y, ACCENT, ticks / 50);
    label(x + 36, y, ACCENT, ".");
    unsigned int fraction = (ticks % 50) * 2;
    if (fraction < 10) label(x + 42, y, ACCENT, "0");
    number(x + (fraction < 10 ? 48 : 42), y, ACCENT, fraction);
}
static int diagnostic_key(UWORD code)
{
    static const char *const phases[ALF_P_COUNT] = {
        "OTHER / REMAINDER", "SPLASH SETUP", "ADF READ / CACHE", "DISK OWNERSHIP",
        "MOTOR WAIT", "SEEK TO 255", "COMMAND ENCODE", "COMMAND DMA",
        "ACK SETTLE", "STATUS CAPTURE", "STATUS DECODE", "DATA CAPTURE",
        "DATA DECODE", "RECORDS / PARSER", "SEEK TO ZERO", "RESTORE / VERIFY",
        "MODEL / SPLASH END", "FIRST MENU DRAW", "LZ4 DECRUNCH", "BLOCK CRC32"
    };
    static const char *const counters[ALF_C_COUNT] = {
        "MBR / SUPERFLOPPY", "PARTITION BPB", "ROOT SECTORS", "FAT SECTORS",
        "FILE SECTORS", "TOTAL REQUESTS", "SET LBA ATTEMPTS", "CAPTURE CACHE HITS",
        "CAPTURE CACHE MISSES", "STATUS CAPTURES", "DATA CAPTURES", "DMA TIMEOUTS",
        "ACK RETRIES", "DECODE FAILURES", "COMMAND DMA STARTS", "STEPS OUT",
        "STEPS BACK", "PARSER INPUT BYTES", "COMPRESSED INPUT BYTES", "VERIFIED BLOCKS"
    };
    if (code == 0x59 && !ui.modal) diagnostic_page = (diagnostic_page + 1) % 3;
    else if (diagnostic_page && code == 0x45) diagnostic_page = 0;
    else return diagnostic_page != 0;
    if (!diagnostic_page) { draw_static(); return 1; }
    alf_banner_end();
    /* The window RastPort can clip the screen title strip. The banner was
     * written directly to the planes, so clear the entire bitmap here. */
    WaitBlit();
    for (int plane = 0; plane < DEPTH; plane++)
        BltClear(rp->BitMap->Planes[plane], (ULONG)rp->BitMap->BytesPerRow * 256, 1);
    const char *report_title=alf_metrics.kind?"LAST LAUNCH":"LIBRARY STARTUP";
#if !defined(ALF_EMULATOR) || defined(ALF_EMULATOR_PROBE) || defined(ALF_ADF_CACHE_BENCHMARK)
    if (!alf_metrics.kind) {
        if (alf_library_cache.outcome==ALF_CACHE_HIT) report_title="STARTUP / SAVED LIBRARY";
        else if (alf_library_cache.outcome==ALF_CACHE_CREATED) report_title="STARTUP / CACHE SAVED";
        else if (alf_library_cache.outcome==ALF_CACHE_UNSAVED) report_title="STARTUP / CACHE NOT SAVED";
    }
#endif
    label(8,19,WHITE,report_title);
    label(8, 29, WHITE, diagnostic_page == 1 ? "EXCLUSIVE SECONDS / 20MS" : "TRANSPORT COUNTERS");
    for (unsigned int i = 0; i < (diagnostic_page == 1 ? ALF_P_COUNT : ALF_C_COUNT); i++) {
        int y = 44 + i * 9;
        label(8, y, MUTED, diagnostic_page == 1 ? phases[i] : counters[i]);
        if (diagnostic_page == 1) elapsed_label(236, y, alf_metrics.ticks[i]);
        else number(248, y, ACCENT, alf_metrics.count[i]);
    }
    label(8, 231, WHITE, "TOTAL SECONDS");
    elapsed_label(236, 231, alf_metrics.total);
    label(8, 249, PINK, "F10 NEXT / ESC BACK");
    return 1;
}
/* Snapshot only visible rows. Copying all 4,096 IDs and favourite flags on
 * every cursor move would make a large library slower than a small one. */
static void remember_display(void)
{
    unsigned int i;
    displayed.count = ui.count;
    displayed.selected = ui.selected;
    displayed.first = ui.first;
    displayed.filter = ui.filter;
    displayed.genre_first = ui.genre_first;
    displayed.modal = ui.modal;
    displayed_preference_notice=preference_notice();
    for (i = ui.first; i < ui.count && i < ui.first + (unsigned int)ALF_VISIBLE_ROWS; i++) {
        displayed.ids[i] = ui.ids[i];
        displayed_favourites[ui.ids[i]] = alf_games[ui.ids[i]].favourite;
    }
}
static int list_changed(void)
{
    unsigned int i;
    if (ui.count != displayed.count || ui.first != displayed.first || ui.filter != displayed.filter)
        return 1;
    for (i = ui.first; i < ui.count && i < ui.first + (unsigned int)ALF_VISIBLE_ROWS; i++) {
        if (ui.ids[i] != displayed.ids[i]) return 1;
    }
    return 0;
}
/* Compare with the last displayed model. A selection move repaints
 * two rows. Scrolling the games or closing a dialog restores the list.
 * Snapshot after drawing so the next input can calculate its own changes. */
static void redraw(void)
{
    uint16_t game = alf_ui_game(&ui);
    int uncovered = displayed.modal && !ui.modal;
    int row;

    if (preference_notice()!=displayed_preference_notice) favourite_notice();
    if (ui.filter != displayed.filter || ui.genre_first != displayed.genre_first) draw_tabs();
    if (uncovered || list_changed()) {
        draw_list(uncovered);
    } else {
        for (row = 0; row < ALF_VISIBLE_ROWS && row + ui.first < ui.count; row++) {
            uint16_t index = row + ui.first;
            if ((index == ui.selected) != (index == displayed.selected))
                draw_row(row);
            else if (alf_games[ui.ids[index]].favourite != displayed_favourites[ui.ids[index]])
                draw_row(row);
        }
    }
    if (ui.modal && game != ALF_NO_GAME) {
#if defined(ALF_EMULATOR) && !defined(ALF_EMULATOR_PROBE)
        draw_dialog(game);
        if (!displayed.modal) save_favourites(1);
#else
        if (!displayed.modal) launch_from_menu(game);
#endif
    }
    remember_display();
}
static int rawkey(UWORD code)
{
    if (code & 0x80) return 0;
    if (code==0x50 && !ui.modal && !diagnostic_page)
        return alf_ui_set_filter(&ui,ui.filter==ALF_FILTER_FAVS?ALF_FILTER_ALL:ALF_FILTER_FAVS);
    if (code==0x58 && !ui.modal && !diagnostic_page) { rebuild_requested=1;return 0; }
    if (diagnostic_key(code)) return 0;
    switch (code) {
    case 0x4c: return action(ALF_UP);
    case 0x4d: return action(ALF_DOWN);
    case 0x4f: return action(ALF_PREV_FILTER);
    case 0x4e: return action(ALF_NEXT_FILTER);
    case 0x40: return action(ALF_FAVOURITE);
    case 0x44: case 0x43: return action(ALF_PLAY);
    case 0x45: return action(ALF_BACK);
    default: return 0;
    }
}
/* Drain the input observer only in UI context. Bound a backlog after disk
 * I/O and discard presses while a dialog/report is active. */
static int poll_amiga_keys(void)
{
    uint32_t sequence=alf_keyboard_sequence(),presses=sequence-keyboard_cursor;
    keyboard_cursor=sequence;
    if (!presses || ui.modal || diagnostic_page) return 0;
    if (presses>8) presses=8;
    last_user_frame=profile_clock();int changed=0;
    while (presses--) {
        random_state^=(profile_clock()<<16)^*(volatile UWORD *)0xdff006;
        changed|=alf_ui_random(&ui,&random_state);
    }
    return changed;
}
/* Mixed RAWKEY/VANILLAKEY needs V36 and drops special keys on KS1.3.
 * Request raw events only, keep controls raw, and convert text with the ROM's
 * RawKeyConvert. Copy the message's dead-key context before ReplyMsg. */
static int keyboard_event_context(ULONG type,UWORD code,UWORD qualifier,APTR previous)
{
    const UWORD commands=IEQUALIFIER_CONTROL|IEQUALIFIER_LALT|IEQUALIFIER_RALT
        |IEQUALIFIER_LCOMMAND|IEQUALIFIER_RCOMMAND;
    if (type==IDCMP_RAWKEY) {
        if (code&IECODE_UP_PREFIX) return 0;
        if (code==0x66 || code==0x67) return 0; /* Observer already counted it. */
        if (qualifier&commands) return 0;
        if (code==0x40 && (qualifier&IEQUALIFIER_REPEAT)) return 0;
        if ((qualifier&(IEQUALIFIER_LSHIFT|IEQUALIFIER_RSHIFT)) && code==0x4c)
            return action(ALF_PAGE_UP);
        if ((qualifier&(IEQUALIFIER_LSHIFT|IEQUALIFIER_RSHIFT)) && code==0x4d)
            return action(ALF_PAGE_DOWN);
        if (code>=0x40) return rawkey(code);
        if (ui.modal || diagnostic_page) return 0;
        int character=alf_keyboard_character(code,qualifier,previous);
        return character>=0?alf_ui_jump(&ui,(unsigned int)character):0;
    }
    if (type!=IDCMP_VANILLAKEY || (qualifier&commands)) return 0;
    if (code==' ') return qualifier&IEQUALIFIER_REPEAT?0:rawkey(0x40);
    if (code=='\r' || code=='\n') return rawkey(0x44);
    if (code==27) return rawkey(0x45);
    if (ui.modal || diagnostic_page) return 0;
    return alf_ui_jump(&ui,code);
}
#ifdef ALF_UI_SMOKE
static int keyboard_event(ULONG type,UWORD code,UWORD qualifier)
{ return keyboard_event_context(type,code,qualifier,0); }
#endif
#if defined(ALF_UI_SMOKE) && defined(ALF_EMULATOR) && !defined(ALF_EMULATOR_PROBE) && !defined(ALF_ADF_CACHE_BENCHMARK)
/* Test the actual ROM input.device -> Intuition mapping, in addition to
 * calling the dispatcher. These synthetic events exist only in emulator smoke;
 * no host keyboard injection/permissions or physical reset chords are used. */
static unsigned int keyboard_delivery(struct IOStdReq *boot)
{
    struct IOStdReq request={0};struct InputEvent event={0};unsigned int passed=0;
    static const UWORD codes[10]={0x28,0x40,0x66,0x67,0x4c,0x4d,0x4f,0x4e,0x4c,0x4d};
    static const UWORD qualifiers[10]={0,0,IEQUALIFIER_LCOMMAND,IEQUALIFIER_RCOMMAND,0,0,0,0,IEQUALIFIER_LSHIFT,IEQUALIFIER_LSHIFT};
    request.io_Message.mn_ReplyPort=boot->io_Message.mn_ReplyPort;
    request.io_Message.mn_Length=sizeof(request);
    if (OpenDevice((CONST_STRPTR)"input.device",0,(struct IORequest *)&request,0)) return 0;
    for (unsigned int test=0;test<10;test++) {
        event.ie_Class=IECLASS_RAWKEY;event.ie_Code=codes[test];event.ie_Qualifier=qualifiers[test];
        request.io_Command=IND_WRITEEVENT;request.io_Data=&event;request.io_Length=sizeof(event);
        uint32_t before=alf_keyboard_sequence();
        if (DoIO((struct IORequest *)&request)) break;
        ULONG expected_type=IDCMP_RAWKEY;
        UWORD expected_code=codes[test];
        for (unsigned int frame=0;frame<20 && !(passed&(1u<<test));frame++) {
            if (test>=2 && test<4 && alf_keyboard_sequence()!=before) passed|=1u<<test;
            struct IntuiMessage *message;
            while ((message=(struct IntuiMessage *)GetMsg(window->UserPort))) {
                if ((test<2 || test>=4) && message->Class==expected_type && message->Code==expected_code
                        && (test<4 || (message->Qualifier&IEQUALIFIER_LSHIFT)==qualifiers[test])) {
                    if (test>=4 || alf_keyboard_character(message->Code,message->Qualifier,
                            message->IAddress?*(APTR *)message->IAddress:0)==(test==0?'l':' ')) passed|=1u<<test;
                }
                if (test>=4 && (message->Class!=IDCMP_RAWKEY || !(message->Code&IECODE_UP_PREFIX)))
                    feature_report.cursor_events[test-4]=(message->Class==IDCMP_RAWKEY?0x10000ul:0x20000ul)|message->Code;
                ReplyMsg((struct Message *)message);
            }
            if (!(passed&(1u<<test))) WaitTOF();
        }
        event.ie_Code=codes[test]|IECODE_UP_PREFIX;event.ie_Qualifier=0;
        (void)DoIO((struct IORequest *)&request);
    }
    CloseDevice((struct IORequest *)&request);
    keyboard_cursor=alf_keyboard_sequence();
    feature_report.cursor_delivery=(passed>>4)&63u;
    return passed&15u;
}
static int smoke_amiga_key(unsigned int code,unsigned int qualifier)
{
    alf_keyboard_test_event(code,qualifier);return poll_amiga_keys();
}
/* Independent bounded expectation for adapter tests on any small fixture. */
static uint16_t expected_letter(unsigned int letter)
{
    if (letter>='a'&&letter<='z') letter-='a'-'A';
    for (unsigned int distance=1;distance<=ui.count;distance++) {
        unsigned int index=ui.selected+distance;if (index>=ui.count) index-=ui.count;
        unsigned int first=(unsigned char)alf_games[ui.ids[index]].title[0];
        if (first>='a'&&first<='z') first-='a'-'A';
        if (first==letter) return ui.ids[index];
    }
    return alf_ui_game(&ui);
}
#endif
/* Use Intuition's double-click interval. A click on a star, tab, blank
 * space or a different title can never complete a pending launch. */
static uint16_t clicked_game = ALF_NO_GAME;
static int mouse_click(int x, int y, ULONG seconds, ULONG micros)
{
    static ULONG last_seconds, last_micros;
    static int last_x, last_y;
    uint16_t previous = clicked_game;
    clicked_game = ALF_NO_GAME;
    if (diagnostic_page) { diagnostic_key(0x45); return 0; }
    if (ui.modal) return action(ALF_BACK);
    if (y >= TAB_Y && y < TAB_Y + TAB_HEIGHT) {
        if (x >= ALL_X && x < ALL_X + ALL_WIDTH) return alf_ui_set_filter(&ui, ALF_FILTER_ALL);
        if (x >= FAVS_X && x < FAVS_X + FAVS_WIDTH) return alf_ui_set_filter(&ui, ALF_FILTER_FAVS);
        if (x >= PAN_LEFT && x < ALF_TAB_BEGIN) return alf_ui_scroll_categories(&ui, -1);
        if (x >= PAN_RIGHT && x < PAN_RIGHT + PAN_WIDTH) return alf_ui_scroll_categories(&ui, 1);
        struct alf_tabs tabs;
        alf_ui_tabs(&ui, &tabs);
        for (unsigned int i=0; i<tabs.count; i++) {
            const struct alf_tab *tab = &tabs.items[i];
            if (x >= tab->x && x < tab->x + tab->width)
                return alf_ui_set_filter(&ui, tab->filter);
        }
        return 0;
    }
    if (inside(x, y, LIST_X, LIST_Y, LIST_WIDTH, ALF_VISIBLE_ROWS * ROW_STEP)
        && (y - LIST_Y) % ROW_STEP < ROW_HEIGHT)
    {
        uint16_t index = ui.first + (y-LIST_Y)/ROW_STEP;
        if (index >= ui.count) return 0;
        int changed = alf_ui_select(&ui, index);
        if (x >= STAR_X) return changed | action(ALF_FAVOURITE);
        if (!changed && previous == alf_ui_game(&ui)
                && inside(x, y, last_x-4, last_y-4, 9, 9)
                && DoubleClick(last_seconds, last_micros, seconds, micros))
            return action(ALF_PLAY);
        clicked_game = alf_ui_game(&ui);
        last_x = x;
        last_y = y;
        last_seconds = seconds;
        last_micros = micros;
        return changed;
    }
    return 0;
}
#ifdef ALF_UI_SMOKE
static int mouse(int x, int y)
{
    return mouse_click(x, y, 0, 0);
}
#endif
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
    /* Keep the timing clock alive even if Exec has no free signal bit.
     * The input loop can fall back to WaitTOF; Signal(task, 0) is harmless. */
    vblank.task = FindTask(0);
    vblank.mask = signal_bit < 0 ? 0 : 1UL << signal_bit;
    vblank_server.is_Node.ln_Type = NT_INTERRUPT;
    vblank_server.is_Node.ln_Pri = -10;
    vblank_server.is_Node.ln_Name = "A.L.F. joystick tick";
    vblank_server.is_Data = &vblank;
    vblank_server.is_Code = alf_vblank;
    AddIntServer(INTB_VERTB, &vblank_server);
}
static uint32_t profile_clock(void) { return vblank.frames; }
#ifdef ALF_UI_SMOKE
#ifdef ALF_EMULATOR_PROBE
extern void alf_mfm_smoke(void *, uint32_t (*)(void), unsigned int);
extern int alf_catalog_smoke(struct alf_catalog_parser *, const uint8_t *, size_t,
                              uint32_t (*)(void), void *);
#endif
extern void alf_smoke_break(struct BitMap *bitmap, ULONG value);
extern void alf_splash_break(struct BitMap *, ULONG, UWORD *);
static void capture_menu(ULONG value)
{
    alf_splash_break(rp->BitMap, value, alf_splash_capture_palette());
}
static ULONG scanlines(void)
{
    ULONG frames;
    UWORD high, low, check;
    do {
        frames = vblank.frames;
        high = *(volatile UWORD *)0xdff004;
        low = *(volatile UWORD *)0xdff006;
        check = *(volatile UWORD *)0xdff004;
    } while (frames != vblank.frames || ((high ^ check) & 1));
    ULONG beam = ((ULONG)(high & 1) << 16) | low;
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
    capture_menu(elapsed);
}
#endif

/* Worker I/O never owns mutable UI state. Finish in the UI task, and retain
 * a dirty page if the user edited it while its previous snapshot was saving. */
static void poll_favourites(void)
{
    int result,status=alf_favourites_worker_poll(&result);
    if (status<0) {
        if (preferences && alf_preferences_pending(preferences)) preferences_failed=1;
    } else if (status && preferences_busy) {
        alf_preferences_finish(preferences,&preferences_job,result);preferences_busy=0;
        if (result) preferences_failed=1;
        else saved_at=profile_clock();
    }
    if (preference_notice()!=displayed_preference_notice) {
        if (!diagnostic_page) {
            favourite_notice();displayed_preference_notice=preference_notice();
        }
    }
}
static void save_favourites(int all)
{
    do {
        poll_favourites();
        /* Even an unrelated preference error must drain an already running
         * writer before launch/F9 can hand the disk controller to raw DA. */
        if (all && preferences_busy) { WaitTOF();continue; }
        if (preferences_failed || !preferences) return;
        if (!preferences_busy && alf_preferences_pending(preferences)
                && alf_favourites_worker_ready()) {
            if (alf_preferences_prepare(preferences,&preferences_job)<0) { preferences_failed=1;return; }
            preferences_busy=alf_favourites_worker_submit(&preferences_job);
        }
        if (!all || (!preferences_busy && !alf_preferences_pending(preferences))) return;
        WaitTOF();
    } while (all);
}
#ifndef ALF_EMULATOR
static void catalog_reading(void)
{
    alf_splash_status("READING GAME LIST");
}
#endif
static void load_library(struct IOStdReq *boot_io, int force)
{
#if defined(ALF_EMULATOR) && !defined(ALF_ADF_CACHE_BENCHMARK)
    struct alf_catalog_parser parser;
#endif
    enum alf_catalog_read_result result;
    int count=-1, i;
#ifdef ALF_EMULATOR
    (void)force;
#endif
#ifdef ALF_ADF_CACHE_BENCHMARK
    uint32_t allocation_start = scanlines();
    if (!catalog_games) {
    /* Guards surround the complete maximum record array; no second copy. */
    uint8_t *allocation = AllocMem(ALF_GAME_COUNT * sizeof(*catalog_games) + 16, MEMF_PUBLIC);
    catalog_games = allocation ? (struct alf_catalog_game *)(allocation + 8) : 0;
    }
    alf_cache_benchmark.allocation_lines = scanlines() - allocation_start;
#else
    if (!catalog_games) catalog_games = AllocMem(ALF_GAME_COUNT * sizeof(*catalog_games), MEMF_PUBLIC);
#endif
    if (!catalog_games) { catalog_error = "NOT ENOUGH MEMORY FOR LIBRARY"; return; }
#if defined(ALF_EMULATOR) && !defined(ALF_ADF_CACHE_BENCHMARK)
    alf_catalog_begin(&parser, catalog_games, ALF_GAME_COUNT);
#endif
#if defined(ALF_UI_SMOKE) && defined(ALF_EMULATOR_PROBE)
    if (!alf_smoke_catalog_memory()) { catalog_error = "NOT ENOUGH CHIP MEMORY"; return; }
#endif

#ifdef ALF_ADF_CACHE_BENCHMARK
    count = alf_benchmark_read_adf(boot_io, catalog_games, scanlines);
    if (count < 0) { catalog_error = "ADF CACHE BENCHMARK FAILED"; return; }
    result = ALF_CATALOG_READ;
#elif defined(ALF_EMULATOR)
#include "alf_catalog_emulator.inc"
#if defined(ALF_UI_SMOKE) && defined(ALF_EMULATOR_PROBE)
    result = alf_catalog_smoke(&parser, fixture, sizeof(fixture),
                                scanlines, rp->BitMap) ? ALF_CATALOG_INVALID : ALF_CATALOG_READ;
#else
    struct alf_packed_stream *packed = AllocMem(sizeof(*packed), MEMF_PUBLIC);
    if (!packed) { catalog_error = "NOT ENOUGH MEMORY FOR CATALOG"; return; }
    alf_packed_begin(packed, &parser);
    result = ALF_CATALOG_READ;
    for (size_t at = 0; at < sizeof(fixture); at += 512) {
        size_t take = sizeof(fixture)-at < 512 ? sizeof(fixture)-at : 512;
        alf_metrics.count[ALF_C_INPUT_BYTES] += take;
        if (alf_packed_feed(packed, fixture+at, take)) { result = ALF_CATALOG_INVALID; break; }
        alf_splash_progress(parser.count, ALF_PREVIEW_GAMES);
    }
    if (alf_packed_finish(packed)) result = ALF_CATALOG_INVALID;
    FreeMem(packed, sizeof(*packed));
#endif
    (void)boot_io;
#else
    size_t loaded=0;
    result=alf_df0_load_library(boot_io,catalog_games,ALF_GAME_COUNT,&loaded,force,catalog_reading);
    count=(int)loaded;
#endif
    switch (result) {
    case ALF_CATALOG_READ: break;
    case ALF_CATALOG_MEMORY: catalog_error = "NOT ENOUGH MEMORY FOR CATALOG"; return;
    case ALF_CATALOG_INVALID: catalog_error = "INVALID " ALF_CATALOG_NAME; return;
    case ALF_CATALOG_NOT_READ: catalog_error = "FLASHFLOPPY DID NOT REPLY"; return;
    case ALF_CATALOG_MISSING: catalog_error = ALF_CATALOG_NAME " MISSING FROM USB ROOT"; return;
    case ALF_CATALOG_SIZE: catalog_error = ALF_CATALOG_NAME " IS EMPTY OR TOO LARGE"; return;
    case ALF_CATALOG_SCAN_LIMIT: catalog_error = "USB ROOT SEARCH LIMIT REACHED"; return;
    case ALF_CATALOG_FAT: catalog_error = "FAT32 USB VOLUME COULD NOT BE READ"; return;
    default: catalog_error = "USB READ FAILED"; return;
    }
    unsigned int parent = alf_profile_enter(ALF_P_MODEL);
#ifdef ALF_ADF_CACHE_BENCHMARK
    uint32_t bind_start = scanlines();
#elif defined(ALF_EMULATOR)
    count = alf_catalog_finish(&parser);
#endif
    if (count < 0) {
        catalog_error = "INVALID " ALF_CATALOG_NAME;
        alf_profile_leave(parent);
        return;
    }
    for (i = 0; i < count; i++) {
        struct alf_catalog_game *entry = &catalog_games[i];
        alf_games[i].title = entry->title;
        alf_games[i].disks = entry->disks;
        alf_games[i].genre = entry->genre;
        alf_games[i].year = entry->year;
        alf_games[i].category = entry->category;
        alf_games[i].favourite = entry->favourite;
        alf_game_targets[i].name = entry->image;
        alf_game_targets[i].folder = entry->folder[0] ? entry->folder : 0;
        alf_game_targets[i].cylinder_crc = entry->crc;
        alf_game_targets[i].sample_sector = entry->sample_sector;
        alf_game_targets[i].sample_crc = entry->sample_crc;
    }
    alf_game_count = count;
    alf_splash_progress(count,count);
    alf_splash_status("RESTORING YOUR FAVOURITES");
    load_favourites(boot_io);
#if defined(ALF_UI_SMOKE) && !defined(ALF_EMULATOR_PROBE) && !defined(ALF_ADF_CACHE_BENCHMARK)
    feature_report.startup_favourite=alf_game_count>1?alf_games[1].favourite:0;
    feature_report.startup_generation=preferences?preferences->generation:0;
#endif
#ifdef ALF_ADF_CACHE_BENCHMARK
    alf_cache_benchmark.bind_lines = scanlines() - bind_start;
#endif
    alf_profile_leave(parent);
}

void ui_main(struct IOStdReq *boot_io)
{
    struct IntuiMessage *message;
    struct TextFont *compact;
    ULONG input_mask;
#ifdef ALF_UI_SMOKE
    ULONG start;
#ifdef ALF_ADF_CACHE_BENCHMARK
    uint32_t benchmark_start, model_start, draw_start;
#endif
#endif
    unsigned int previous = 0, held = 0;
#if !defined(ALF_EMULATOR) || defined(ALF_EMULATOR_PROBE)
    launcher_disk = boot_io;
#endif
    (void)alf_favourites_worker_start(boot_io);
    (void)alf_keyboard_start(boot_io);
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
#ifdef ALF_UI_SMOKE
    start = scanlines();
#endif
#ifdef ALF_ADF_CACHE_BENCHMARK
    benchmark_start = scanlines();
#endif
    alf_profile_begin(profile_clock, 0);
    unsigned int profile_parent = alf_profile_enter(ALF_P_SPLASH);
    alf_splash_begin(screen, rp);
    alf_profile_leave(profile_parent);
#ifdef ALF_UI_SMOKE
    ULONG splash_setup = scanlines() - start;
#ifdef ALF_ADF_CACHE_BENCHMARK
    alf_cache_benchmark.splash_lines = splash_setup;
#endif
#endif
#if defined(ALF_EMULATOR) && !defined(ALF_ADF_CACHE_BENCHMARK)
    /* A finite simulated read makes the emulator fixture's load visible. */
    for (unsigned int frame = 0; frame < 300; frame++) {
        WaitTOF();
        /* Only the emulator fixture has a timed visual demonstration. Real
         * boots publish actual parsed/decompressed counts without extra waits. */
        if (frame==50) { alf_splash_status("OPENING SAVED LIBRARY");alf_splash_progress(ALF_PREVIEW_GAMES/4, ALF_PREVIEW_GAMES); }
        if (frame==150) alf_splash_progress(5*ALF_PREVIEW_GAMES/8, ALF_PREVIEW_GAMES);
        if (frame==250) alf_splash_progress(ALF_PREVIEW_GAMES, ALF_PREVIEW_GAMES);
#ifdef ALF_UI_SMOKE
        if (frame == 60 || frame == 180) {
            alf_splash_break(rp->BitMap, frame == 60 ? splash_setup : frame, alf_splash_capture_palette());
#ifdef ALF_EMULATOR_PROBE
            if (frame == 60) {
                alf_mfm_smoke(rp->BitMap, scanlines, 1);
                ULONG measured = scanlines();
                alf_smoke_seek_pacing();
                alf_splash_break(rp->BitMap, scanlines() - measured, alf_splash_capture_palette());
            }
#endif
        }
#endif
    }
#ifdef ALF_SPLASH_PREVIEW
    /* Explicit visual preview only: Enter/click dismisses, with no ROM key
     * injection. The runtime has no artificial minimum splash duration. */
    alf_splash_status("PRESS ENTER TO OPEN LIBRARY");
    int dismissed = 0;
    while (!dismissed) {
        WaitTOF();
        poll_favourites();
        /* Preview waits for Enter/Space; game-key polling starts at the menu. */
        while ((message = (struct IntuiMessage *)GetMsg(window->UserPort))) {
            if ((message->Class == IDCMP_RAWKEY && (message->Code == 0x44 || message->Code == 0x40))
                || (message->Class==IDCMP_VANILLAKEY && (message->Code=='\r' || message->Code==' '))
                || (message->Class == IDCMP_MOUSEBUTTONS && message->Code == SELECTDOWN)) dismissed = 1;
            ReplyMsg((struct Message *)message);
        }
    }
#endif
#endif
    catalog_error=0;
    /* Hold the left mouse button during startup, or press F9 later, to
     * deliberately bypass a saved cache. No encoder navigation is required. */
    load_library(boot_io,!(*(volatile UBYTE *)0xbfe001 & 0x40));
#ifdef ALF_ADF_CACHE_BENCHMARK
    model_start = scanlines();
#endif
    profile_parent = alf_profile_enter(ALF_P_MODEL);
    alf_splash_status("PREPARING LIBRARY");
    alf_ui_init(&ui);
    remember_display();
#ifdef ALF_UI_SMOKE
    WaitTOF();
    start = scanlines();
#endif
    init_rows();
    alf_splash_end();
    LoadRGB4(&screen->ViewPort, palette, 1 << DEPTH);
#ifdef ALF_ADF_CACHE_BENCHMARK
    alf_cache_benchmark.model_lines = scanlines() - model_start;
#endif
    alf_profile_leave(profile_parent);
#if defined(ALF_UI_SMOKE) && defined(ALF_EMULATOR_PROBE)
    alf_mfm_smoke(rp->BitMap, scanlines, 0);
    start = scanlines();
    alf_smoke_seek_pacing();
    alf_smoke_break(rp->BitMap, scanlines() - start);
    start = scanlines();
    uint32_t crc = alf_smoke_cylinder_crc();
    alf_smoke_break(rp->BitMap, crc == UINT32_C(0xe32b3905) ? scanlines() - start : ~0UL);
    start = scanlines();
#endif
#ifdef ALF_ADF_CACHE_BENCHMARK
    draw_start = scanlines();
#endif
    profile_parent = alf_profile_enter(ALF_P_DRAW);
    draw_static();
    WaitBlit();
    alf_profile_leave(profile_parent);
    alf_profile_end();
#ifdef ALF_ADF_CACHE_BENCHMARK
    alf_cache_benchmark.draw_lines = scanlines() - draw_start;
    alf_cache_benchmark.startup_lines = scanlines() - benchmark_start;
    /* Check final coexistence after preferences and genre indexing are live;
     * the loader's earlier free-memory snapshot does not include that work. */
    alf_cache_benchmark.free_chip=AvailMem(MEMF_CHIP);
    alf_cache_benchmark.free_public=AvailMem(MEMF_PUBLIC);
    UBYTE *dma_headroom=AllocMem(22*512,MEMF_CHIP);
    if (!preferences || preferences_failed || !dma_headroom)
        alf_cache_benchmark.failure=__LINE__;
    if (dma_headroom) FreeMem(dma_headroom,22*512);
    /* Independent C vectors and mapping checks stay outside startup timing. */
    if (!alf_cache_benchmark.failure) {
        alf_cache_benchmark.check_failure = alf_cache_check_vectors(0, &alf_cache_benchmark.check_cases);
        if (alf_cache_benchmark.check_failure) alf_cache_benchmark.failure = __LINE__;
    }
    if (!alf_cache_benchmark.failure
        && !alf_benchmark_targets_ok(alf_game_targets, catalog_games))
        alf_cache_benchmark.failure = __LINE__;
    alf_smoke_break(rp->BitMap, (ULONG)&alf_cache_benchmark);
#endif
#ifdef ALF_UI_SMOKE
    /* Test-only scripted calls use the same input adapters and renderer.
     * Break after completed frames so the host can read actual chip planes. */
    {
        capture_frame(start);
        /* Idle a fraction of a second. Only the header palette may change. */
        for (int i=0; i<12; i++) WaitTOF();
        capture_frame(scanlines());
        alf_smoke_break(rp->BitMap, (ULONG)&alf_metrics);
        WaitTOF();
        start = scanlines();
        rawkey(0x4d); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        rawkey(0x44); redraw();
        capture_frame(start);
#ifdef ALF_EMULATOR_PROBE
        alf_smoke_break(rp->BitMap, launch_result);
#endif
        WaitTOF();
        start = scanlines();
        rawkey(0x45); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        keyboard_event(IDCMP_VANILLAKEY,' ',0); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        keyboard_event(IDCMP_VANILLAKEY,' ',0);alf_ui_set_filter(&ui,ALF_FILTER_FAVS);
        while (ui.count) action(ALF_FAVOURITE);
        redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        mouse(ALL_X+8, TAB_Y+9); mouse(LIST_X+20, LIST_Y+ROW_STEP+5); redraw();
        capture_frame(start);
        WaitTOF();
        start = scanlines();
        for (int step = 0; step < ALF_VISIBLE_ROWS; step++) rawkey(0x4d);
        rawkey(0x4c); redraw();
        capture_frame(start);
        alf_ui_select(&ui, ui.count ? ui.count - 1 : 0);
        redraw();
        capture_menu((ULONG)alf_game_count << 16 | alf_ui_game(&ui));
#ifdef ALF_EMULATOR_PROBE
        alf_smoke_break(rp->BitMap, (ULONG)&alf_metrics);
#endif
        start = scanlines(); rawkey(0x59); capture_frame(start);
        start = scanlines(); rawkey(0x59); capture_frame(start);
        start = scanlines(); rawkey(0x45); capture_frame(start);
    }
#endif
#if defined(ALF_UI_SMOKE) && defined(ALF_EMULATOR) && !defined(ALF_EMULATOR_PROBE) && !defined(ALF_ADF_CACHE_BENCHMARK)
    /* Native feature checks use the same keyboard, mouse, model and writer.
     * Host verifies live bitplanes, then cold-boots a disposable written ADF. */
#define FEATURE_CHECK(test) do { if (!(test) && !feature_report.failure) feature_report.failure=__LINE__; } while (0)
    alf_ui_set_filter(&ui,ALF_FILTER_ALL);alf_ui_select(&ui,0);
    draw_static();remember_display();capture_frame(scanlines());
    struct alf_tabs tabs;
    alf_ui_tabs(&ui, &tabs);
    while (tabs.right) {
        uint16_t start = ui.genre_first;
        mouse(PAN_RIGHT+7, TAB_Y+9);
        FEATURE_CHECK(ui.genre_first == start+1);
        if (ui.genre_first == start) break;
        alf_ui_tabs(&ui, &tabs);
    }
    feature_report.pan_first=ui.genre_first;
    FEATURE_CHECK(ui.filter==ALF_FILTER_ALL && alf_ui_game(&ui)==0);
    FEATURE_CHECK(!mouse(PAN_RIGHT+7, TAB_Y+9));
    redraw();capture_frame(scanlines());
    if (tabs.left) {
        FEATURE_CHECK(mouse(PAN_LEFT+7, TAB_Y+9));
        FEATURE_CHECK(mouse(PAN_RIGHT+7, TAB_Y+9));
    }
    /* The final visible tab must work by mouse and by left-wrap from ALL. */
    if (tabs.count) {
        struct alf_tab *last = &tabs.items[tabs.count-1];
        FEATURE_CHECK(mouse(last->x+last->width-1, TAB_Y+9));
        FEATURE_CHECK(ui.filter == alf_ui_filter_count()-1);
        FEATURE_CHECK(rawkey(0x4e) && ui.filter == ALF_FILTER_ALL && !ui.genre_first);
        FEATURE_CHECK(rawkey(0x4f) && ui.filter == last->filter);
    }
    feature_report.categories=alf_ui_filter_count()-2u;feature_report.last_filter=ui.filter;
    alf_ui_tabs(&ui, &tabs);
    FEATURE_CHECK(ui.filter>=ui.genre_first+2u && ui.filter<tabs.end+2u);
    redraw();capture_frame(scanlines());
    /* Exercise mapped text and raw controls through the live dispatcher. */
#define KEY_CHECK(test) do { feature_report.keyboard_checks++;FEATURE_CHECK(test); } while (0)
    feature_report.input_delivery=keyboard_delivery(boot_io);
    KEY_CHECK(feature_report.input_delivery==15);
    KEY_CHECK(feature_report.cursor_delivery==63);
    alf_ui_set_filter(&ui,ALF_FILTER_ALL);alf_ui_select(&ui,0);
    unsigned int letter=(unsigned char)alf_games[1].title[0];
    uint32_t letter_start=scanlines();
    for (unsigned int press=0;press<3;press++) {
        unsigned int key=letter;
        if (press==1 && key>='A'&&key<='Z') key+='a'-'A';
        uint16_t expected=expected_letter(key);keyboard_event(IDCMP_VANILLAKEY,key,0);
        KEY_CHECK(alf_ui_game(&ui)==expected && !ui.modal && ui.filter==ALF_FILTER_ALL);
    }
    feature_report.letter_game=alf_ui_game(&ui);redraw();capture_frame(letter_start);
    uint16_t key_game=alf_ui_game(&ui);unsigned int initial=alf_games[key_game].favourite;
    keyboard_event(IDCMP_VANILLAKEY,' ',0);
    KEY_CHECK(alf_games[key_game].favourite!=initial && !ui.modal);
    keyboard_event(IDCMP_VANILLAKEY,' ',IEQUALIFIER_REPEAT);
    KEY_CHECK(alf_games[key_game].favourite!=initial && !ui.modal);
    keyboard_event(IDCMP_VANILLAKEY,' ',0);
    KEY_CHECK(alf_games[key_game].favourite==initial);
    keyboard_event(IDCMP_RAWKEY,0x40,0);KEY_CHECK(alf_games[key_game].favourite!=initial);
    keyboard_event(IDCMP_RAWKEY,0xc0,0);KEY_CHECK(alf_games[key_game].favourite!=initial);
    keyboard_event(IDCMP_RAWKEY,0x40,IEQUALIFIER_REPEAT);KEY_CHECK(alf_games[key_game].favourite!=initial);
    keyboard_event(IDCMP_RAWKEY,0x40,0);KEY_CHECK(alf_games[key_game].favourite==initial);
    uint16_t expected=expected_letter('F');keyboard_event(IDCMP_VANILLAKEY,'F',0);
    KEY_CHECK(alf_games[key_game].favourite==initial && alf_ui_game(&ui)==expected && !ui.modal);
    uint16_t before_random=alf_ui_game(&ui);uint32_t random_start=scanlines();
    smoke_amiga_key(0x66,IEQUALIFIER_LCOMMAND);
    KEY_CHECK(alf_ui_game(&ui)!=before_random && ui.filter==ALF_FILTER_ALL && !ui.modal);
    before_random=alf_ui_game(&ui);smoke_amiga_key(0x67,IEQUALIFIER_RCOMMAND);
    KEY_CHECK(alf_ui_game(&ui)!=before_random && ui.filter==ALF_FILTER_ALL && !ui.modal);
    feature_report.random_game=alf_ui_game(&ui);before_random=alf_ui_game(&ui);
    smoke_amiga_key(0xe7,0);KEY_CHECK(alf_ui_game(&ui)==before_random);
    smoke_amiga_key(0x67,IEQUALIFIER_RCOMMAND|IEQUALIFIER_REPEAT);KEY_CHECK(alf_ui_game(&ui)==before_random);
    smoke_amiga_key(0x66,IEQUALIFIER_LCOMMAND|IEQUALIFIER_CONTROL);KEY_CHECK(alf_ui_game(&ui)==before_random);
    smoke_amiga_key(0x66,IEQUALIFIER_LCOMMAND|IEQUALIFIER_RCOMMAND);KEY_CHECK(alf_ui_game(&ui)==before_random);
    keyboard_event(IDCMP_VANILLAKEY,letter,IEQUALIFIER_CONTROL);KEY_CHECK(alf_ui_game(&ui)==before_random);
    keyboard_event(IDCMP_VANILLAKEY,letter,IEQUALIFIER_LALT);KEY_CHECK(alf_ui_game(&ui)==before_random);
    keyboard_event(IDCMP_VANILLAKEY,letter,IEQUALIFIER_LCOMMAND);KEY_CHECK(alf_ui_game(&ui)==before_random);
    redraw();capture_frame(random_start);
    alf_ui_set_filter(&ui,alf_games[1].category);uint16_t active_filter=ui.filter;
    smoke_amiga_key(0x66,IEQUALIFIER_LCOMMAND);
    KEY_CHECK(ui.filter==active_filter && alf_games[alf_ui_game(&ui)].category==active_filter && !ui.modal);
    keyboard_event(IDCMP_VANILLAKEY,'\r',0);KEY_CHECK(ui.modal);
    key_game=alf_ui_game(&ui);initial=alf_games[key_game].favourite;
    keyboard_event(IDCMP_VANILLAKEY,' ',0);KEY_CHECK(ui.modal && alf_games[key_game].favourite==initial);
    keyboard_event(IDCMP_VANILLAKEY,letter,0);KEY_CHECK(ui.modal && alf_ui_game(&ui)==key_game);
    smoke_amiga_key(0x67,IEQUALIFIER_RCOMMAND);KEY_CHECK(ui.modal && alf_ui_game(&ui)==key_game);
    keyboard_event(IDCMP_VANILLAKEY,27,0);KEY_CHECK(!ui.modal);
    /* A title needs two nearby clicks inside Intuition's time window.
     * A stale click, a star, or the old button area cannot launch it. */
    alf_ui_set_filter(&ui,ALF_FILTER_ALL);alf_ui_select(&ui,0);
    mouse_click(25,LIST_Y+ROW_STEP+4,9,950000);
    mouse_click(25,LIST_Y+4,10,0);
    FEATURE_CHECK(!ui.modal && alf_ui_game(&ui)==0);
    mouse_click(25,LIST_Y+4,15,0);
    FEATURE_CHECK(!ui.modal);
    mouse_click(25,LIST_Y+4,15,100000);
    FEATURE_CHECK(ui.modal);
    action(ALF_BACK);
    mouse_click(270,HINT_Y,16,0);
    FEATURE_CHECK(!ui.modal && alf_ui_game(&ui)==0);
    if (ui.count >= ALF_VISIBLE_ROWS) {
        /* The last selectable scanline is still above the footer. */
        int bottom = LIST_Y + ROW_STEP*ALF_VISIBLE_ROWS;
        mouse_click(25,bottom-2,16,100000);
        FEATURE_CHECK(ui.selected==ALF_VISIBLE_ROWS-1 && !ui.first);
        FEATURE_CHECK(!mouse_click(25,bottom-1,16,150000));
        FEATURE_CHECK(!mouse_click(25,FOOTER_Y,16,200000) && !ui.modal);
        alf_ui_select(&ui,0);
    }
    mouse_click(STAR_X+3,LIST_Y+4,17,0);
    mouse_click(STAR_X+3,LIST_Y+4,17,100000);
    FEATURE_CHECK(!ui.modal);
    /* Restore initial star, and persist the second game as a user override. */
    alf_ui_set_filter(&ui,ALF_FILTER_ALL);alf_ui_select(&ui,0);
    if (!alf_games[0].favourite) action(ALF_FAVOURITE);
    alf_ui_select(&ui,1);
    if (!alf_games[1].favourite) mouse(STAR_X+5,LIST_Y+(ui.selected-ui.first)*ROW_STEP+10);
    FEATURE_CHECK(alf_games[0].favourite && alf_games[1].favourite);
    uint32_t save_start=scanlines();save_favourites(0);
    while (preferences_busy) {
        uint32_t move_start=scanlines();
        alf_ui_select(&ui,ui.selected?0:1);redraw();WaitBlit();
        uint32_t move_lines=scanlines()-move_start;
        if (move_lines>feature_report.max_move_lines) feature_report.max_move_lines=move_lines;
        feature_report.background_moves++;WaitTOF();poll_favourites();
    }
    FEATURE_CHECK(feature_report.background_moves>5);
    save_favourites(0);
    if (preferences_busy) {
        preferences_failed=1; /* Simulate a full-store error during another write. */
        save_favourites(1);FEATURE_CHECK(!preferences_busy);preferences_failed=0;
    }
    save_favourites(1);feature_report.save_lines=scanlines()-save_start;
    FEATURE_CHECK(preferences && !preferences_failed && !alf_preferences_pending(preferences));
    struct alf_cache_disk feature_disk;struct alf_cache_io feature_io;
    int opened=alf_cache_disk_open(&feature_disk,boot_io,0)==0;FEATURE_CHECK(opened);
    if (opened) {
        alf_cache_disk_io(&feature_disk,&feature_io);
        FEATURE_CHECK(!alf_preferences_load(preferences,&feature_io));alf_cache_disk_close(&feature_disk);
    }
    for (uint16_t game=0;game<alf_game_count;game++) alf_games[game].favourite=catalog_games[game].favourite;
    load_favourites(boot_io);
    FEATURE_CHECK(alf_games[0].favourite && alf_games[1].favourite);
    feature_report.saved_generation=preferences->generation;
    feature_report.pending=alf_preferences_pending(preferences);
    feature_report.first_favourite=alf_games[0].favourite;feature_report.second_favourite=alf_games[1].favourite;
    rawkey(0x50); /* Pinned FAVS also has a keyboard shortcut. */
    FEATURE_CHECK(ui.filter==ALF_FILTER_FAVS && ui.count==2);
    key_game=alf_ui_game(&ui);smoke_amiga_key(0x67,IEQUALIFIER_RCOMMAND);
    KEY_CHECK(ui.filter==ALF_FILTER_FAVS && ui.count==2 && alf_ui_game(&ui)!=key_game && !ui.modal);
    expected=expected_letter((unsigned char)alf_games[0].title[0]);
    keyboard_event(IDCMP_VANILLAKEY,(unsigned char)alf_games[0].title[0],0);
    KEY_CHECK(ui.filter==ALF_FILTER_FAVS && alf_ui_game(&ui)==expected);
    alf_ui_select(&ui,0);
#undef KEY_CHECK
    redraw();capture_frame(scanlines());
    alf_smoke_break(rp->BitMap,(ULONG)&feature_report);
    while (preference_notice() == 2) WaitTOF(); /* Stable shortcut row across F9. */
    alf_ui_set_filter(&ui,ALF_FILTER_ALL);alf_ui_select(&ui,0);
    draw_static();remember_display();capture_frame(scanlines());
#undef FEATURE_CHECK
    rawkey(0x58); /* The ordinary smoke runner resumes into an F9 rebuild. */
#endif
#ifdef ALF_ADF_CACHE_BENCHMARK
    alf_benchmark_write_adf(boot_io,catalog_games,scanlines);
    alf_smoke_break(rp->BitMap,(ULONG)&alf_cache_write_report);
#endif
    keyboard_cursor=alf_keyboard_sequence();
    for (;;) {
        int dirty = 0;
        ULONG signals = 0;
        if (vblank.mask) signals = Wait(input_mask | vblank.mask);
        else WaitTOF();
        poll_favourites();
        dirty|=poll_amiga_keys();
        if (dirty) clicked_game=ALF_NO_GAME;
        while ((message = (struct IntuiMessage *)GetMsg(window->UserPort))) {
            ULONG type = message->Class;
            UWORD code = message->Code;
            UWORD qualifier = message->Qualifier;
            WORD x = message->MouseX, y = message->MouseY;
            ULONG seconds = message->Seconds, micros = message->Micros;
            APTR key_previous=type==IDCMP_RAWKEY && message->IAddress?*(APTR *)message->IAddress:0;
            ReplyMsg((struct Message *)message);
            last_user_frame=profile_clock();
            if (type==IDCMP_RAWKEY || type==IDCMP_VANILLAKEY) {
                clicked_game=ALF_NO_GAME;
                dirty|=keyboard_event_context(type,code,qualifier,key_previous);
            }
            if (type == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) dirty |= mouse_click(x, y, seconds, micros);
        }
        if (rebuild_requested) {
            save_favourites(1);
            rebuild_requested=0;catalog_error=0;alf_game_count=0;diagnostic_page=0;
            alf_profile_begin(profile_clock,0);
            alf_splash_begin(screen,rp);
            load_library(boot_io,1);
            alf_ui_init(&ui);init_rows();alf_splash_end();
            LoadRGB4(&screen->ViewPort,palette,1<<DEPTH);
            draw_static();WaitBlit();remember_display();alf_profile_end();
            previous=held=0;dirty=0;
#if defined(ALF_UI_SMOKE) && defined(ALF_EMULATOR) && !defined(ALF_EMULATOR_PROBE) && !defined(ALF_ADF_CACHE_BENCHMARK)
            capture_menu((ULONG)alf_game_count<<16 | alf_ui_game(&ui));
#endif
        }
        if ((!vblank.mask || (signals & vblank.mask)) && !diagnostic_page) {
            /* Port 2 digital joystick runs at video cadence. */
            unsigned int state = 0;
            unsigned int joy = *(volatile UWORD *)0xdff00c;
            if (((joy >> 9) ^ (joy >> 8)) & 1) state |= 1;
            if (((joy >> 1) ^ joy) & 1) state |= 2;
            if (joy & 0x200) state |= 4;
            if (joy & 2) state |= 8;
            if (!(*(volatile UBYTE *)0xbfe001 & 0x80)) state |= 16;
            if (state != previous) held = 0;
            if (state) { last_user_frame=profile_clock();clicked_game=ALF_NO_GAME; }
            if (state && (!held || (held >= 18 && !(held & 3)))) {
                if (state & 1) dirty |= action(ALF_UP);
                else if (state & 2) dirty |= action(ALF_DOWN);
                else if (!held && (state & 4)) dirty |= action(ALF_PREV_FILTER);
                else if (!held && (state & 8)) dirty |= action(ALF_NEXT_FILTER);
                if (!held && (state & 16)) dirty |= action(ALF_PLAY);
            }
            if (state && held < 1000) held++;
            previous = state;
        }
        if (dirty) redraw();
        if (!ui.modal && !diagnostic_page && profile_clock()-last_user_frame>=50u)
            save_favourites(0);
    }
}
