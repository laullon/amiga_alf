#ifndef ALF_UI_MODEL_H
#define ALF_UI_MODEL_H
#include <stdint.h>
#define ALF_GAME_COUNT 4096
#define ALF_VISIBLE_ROWS 8
#define ALF_NO_GAME UINT16_MAX
#define ALF_FILTER_ALL 0u
#define ALF_FILTER_FAVS 1u
/* Horizontal genre window in 320-pixel mode. Tab spans are half-open.
 * A one-letter name occupies one six-pixel cell plus ten pixels of spacing. */
#define ALF_TAB_BEGIN 97
#define ALF_TAB_END 300
#define ALF_TAB_MAX_VISIBLE ((ALF_TAB_END-ALF_TAB_BEGIN)/16)
struct alf_tab { uint16_t filter, x, width; };
struct alf_tabs {
    struct alf_tab items[ALF_TAB_MAX_VISIBLE];
    uint16_t count, end; /* end is the first off-screen genre ordinal */
    uint8_t left, right;
};
struct alf_game {
    const char *title, *genre, *year;
    uint16_t category; /* UI-derived genre ID; independent of the cache byte. */
    unsigned char disks, favourite;
};
/* List positions and category IDs are 16-bit. genre_first is a genre ordinal,
 * excluding the two pinned filters. No catalog-sized work on cursor moves. */
struct alf_ui {
    uint16_t ids[ALF_GAME_COUNT], count, selected, first, filter, genre_first;
    uint8_t modal;
};
enum alf_action { ALF_UP, ALF_DOWN, ALF_PREV_FILTER, ALF_NEXT_FILTER, ALF_FAVOURITE, ALF_PLAY, ALF_BACK, ALF_PAGE_UP, ALF_PAGE_DOWN };
extern struct alf_game alf_games[ALF_GAME_COUNT];
extern uint16_t alf_game_count;
void alf_ui_init(struct alf_ui *ui);
uint16_t alf_ui_game(const struct alf_ui *ui);
uint16_t alf_ui_filter_count(void);
const char *alf_ui_filter_name(uint16_t filter);
int alf_ui_set_filter(struct alf_ui *ui, uint16_t filter);
void alf_ui_tabs(const struct alf_ui *ui, struct alf_tabs *tabs);
int alf_ui_scroll_categories(struct alf_ui *ui, int direction);
int alf_ui_action(struct alf_ui *ui, enum alf_action action);
int alf_ui_select(struct alf_ui *ui, uint16_t index);
/* Search only the active filtered list, after the cursor and wrapping once.
 * ASCII letters/digits are case insensitive. Neither operation launches. */
int alf_ui_jump(struct alf_ui *ui, unsigned int character);
int alf_ui_random(struct alf_ui *ui, uint32_t *state);
#endif
