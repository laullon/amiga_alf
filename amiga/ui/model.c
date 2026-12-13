#include "model.h"
struct alf_game alf_games[ALF_GAME_COUNT];
uint16_t alf_game_count;
/* Deduplicate before sorting: most libraries have few genres and thousands
 * of games. The 16 KiB hash table is reused as representative-to-filter ranks;
 * the 8 KiB directory sorts only distinct names, with bounded heap sort. */
static uint16_t genre_order[ALF_GAME_COUNT], genre_hash[ALF_GAME_COUNT*2], genre_count;
static const char *genre(uint16_t id)
{ return alf_games[id].genre && alf_games[id].genre[0] ? alf_games[id].genre : "UNKNOWN"; }
static int compare(uint16_t a, uint16_t b)
{
    const unsigned char *x=(const unsigned char *)genre(a), *y=(const unsigned char *)genre(b);
    while (*x && *x==*y) { x++;y++; }
    return (int)*x-(int)*y;
}
static void sift(uint16_t root, uint16_t count)
{
    uint16_t value=genre_order[root];
    while ((uint32_t)root*2u+1u<count) {
        uint16_t child=root*2u+1u;
        if (child+1u<count && compare(genre_order[child],genre_order[child+1])<0) child++;
        if (compare(value,genre_order[child])>=0) break;
        genre_order[root]=genre_order[child];root=child;
    }
    genre_order[root]=value;
}
static void categories(void)
{
    for (unsigned int i=0;i<ALF_GAME_COUNT*2u;i++) genre_hash[i]=0;
    genre_count=0;
    for (uint16_t i=0;i<alf_game_count;i++) {
        const unsigned char *name=(const unsigned char *)genre(i);uint16_t hash=5381;
        while (*name) { hash=(uint16_t)(((uint16_t)(hash<<5)+hash)^*name);name++; }
        unsigned int slot=hash&(ALF_GAME_COUNT*2u-1u);
        while (genre_hash[slot] && compare(i,genre_hash[slot]-1u))
            slot=(slot+1u)&(ALF_GAME_COUNT*2u-1u);
        if (!genre_hash[slot]) {
            genre_hash[slot]=i+1u;genre_order[genre_count++]=i;
        }
        alf_games[i].category=genre_hash[slot]+1u; /* representative game + 2 */
    }
    for (uint16_t i=genre_count/2;i;i--) sift(i-1,genre_count);
    for (uint16_t count=genre_count;count>1;count--) {
        uint16_t t=genre_order[0];genre_order[0]=genre_order[count-1];genre_order[count-1]=t;
        sift(0,count-1);
    }
    /* Hash lookup is finished, so reuse its storage instead of a third array. */
    for (uint16_t i=0;i<genre_count;i++) genre_hash[genre_order[i]]=i+2u;
    for (uint16_t i=0;i<alf_game_count;i++) alf_games[i].category=genre_hash[alf_games[i].category-2u];
}
uint16_t alf_ui_filter_count(void) { return genre_count+2u; }
const char *alf_ui_filter_name(uint16_t filter)
{
    if (filter==ALF_FILTER_ALL) return "ALL";
    if (filter==ALF_FILTER_FAVS) return "FAVS";
    return filter<alf_ui_filter_count()?genre(genre_order[filter-2u]):"";
}
/* A shared layout keeps the renderer, mouse and keyboard on the same
 * boundaries. The catalog limits names to nine six-pixel cells. */
static unsigned int tab_span(uint16_t ordinal)
{
    const char *name = alf_ui_filter_name(ordinal + 2u);
    unsigned int length = 0;
    while (name[length]) length++;
    return length * 6 + 10; /* four pixels on each side and a two-pixel gap */
}
void alf_ui_tabs(const struct alf_ui *ui, struct alf_tabs *tabs)
{
    uint16_t at = ui->genre_first;
    unsigned int x = ALF_TAB_BEGIN;
    tabs->count = 0;
    tabs->left = at != 0;
    while (at < genre_count && tabs->count < ALF_TAB_MAX_VISIBLE) {
        unsigned int span = tab_span(at);
        if (x + span > ALF_TAB_END) break;
        struct alf_tab *tab = &tabs->items[tabs->count++];
        tab->filter = at + 2u;
        tab->x = x;
        tab->width = span - 2;
        x += span;
        at++;
    }
    tabs->end = at;
    tabs->right = at < genre_count;
}
/* Fit the target and as many predecessors as possible without shifting a
 * visible tab. Wrapping ALL -> last costs at most one screen of measurements
 * even if all 4096 games have distinct genres. */
static void reveal_filter(struct alf_ui *ui)
{
    if (ui->filter < 2) {
        /* After wraparound, Right from FAVS should select its neighbour. */
        ui->genre_first = 0;
        return;
    }
    uint16_t at = ui->filter - 2;
    unsigned int remaining = ALF_TAB_END - ALF_TAB_BEGIN - tab_span(at);
    while (at > ui->genre_first) {
        unsigned int span = tab_span(at - 1);
        if (span > remaining) break;
        remaining -= span;
        at--;
    }
    ui->genre_first = at;
}
int alf_ui_scroll_categories(struct alf_ui *ui, int direction)
{
    if (ui->modal || !direction) return 0;
    if (direction < 0) {
        if (!ui->genre_first) return 0;
        ui->genre_first--;
    } else {
        struct alf_tabs tabs;
        alf_ui_tabs(ui, &tabs);
        if (!tabs.right) return 0;
        ui->genre_first++;
    }
    return 1;
}
uint16_t alf_ui_game(const struct alf_ui *ui)
{ return ui->count ? ui->ids[ui->selected] : ALF_NO_GAME; }
static void reveal_selection(struct alf_ui *ui)
{
    if (ui->selected<ui->first) ui->first=ui->selected;
    else if (ui->selected>=ui->first+ALF_VISIBLE_ROWS) ui->first=ui->selected-ALF_VISIBLE_ROWS+1;
}
static void refresh(struct alf_ui *ui, uint16_t keep, uint16_t fallback)
{
    int found=0;ui->count=ui->selected=ui->first=0;
    for (uint16_t i=0;i<alf_game_count;i++) {
        if (ui->filter==ALF_FILTER_ALL || (ui->filter==ALF_FILTER_FAVS?alf_games[i].favourite:alf_games[i].category==ui->filter)) {
            if (i==keep) { ui->selected=ui->count;found=1; }
            ui->ids[ui->count++]=i;
        }
    }
    if (!found && ui->count) ui->selected=fallback<ui->count?fallback:ui->count-1u;
    reveal_selection(ui);
}
void alf_ui_init(struct alf_ui *ui)
{
    categories();ui->filter=ui->genre_first=ui->modal=0;
    refresh(ui,ALF_NO_GAME,0);
}
int alf_ui_set_filter(struct alf_ui *ui, uint16_t filter)
{
    if (ui->modal || filter>=alf_ui_filter_count()) return 0;
    if (filter==ui->filter) {
        uint16_t previous=ui->genre_first;reveal_filter(ui);return previous!=ui->genre_first;
    }
    uint16_t keep=alf_ui_game(ui);ui->filter=filter;reveal_filter(ui);
    refresh(ui,keep,0);return 1;
}
int alf_ui_select(struct alf_ui *ui, uint16_t index)
{
    if (ui->modal || index>=ui->count || index==ui->selected) return 0;
    ui->selected=index;reveal_selection(ui);return 1;
}
static unsigned int upper(unsigned int c)
{ return c>='a' && c<='z'?c-('a'-'A'):c; }
int alf_ui_jump(struct alf_ui *ui,unsigned int character)
{
    character=upper(character);
    if (ui->modal || !ui->count || !((character>='A'&&character<='Z')
            ||(character>='0'&&character<='9'))) return 0;
    uint16_t at=ui->selected;
    for (uint16_t visited=0;visited<ui->count;visited++) {
        if (++at==ui->count) at=0;
        const char *title=alf_games[ui->ids[at]].title;
        if (title && upper((unsigned char)title[0])==character) return alf_ui_select(ui,at);
    }
    return 0;
}
int alf_ui_random(struct alf_ui *ui,uint32_t *state)
{
    if (ui->modal || ui->count<2) return 0;
    uint32_t value=*state?*state:UINT32_C(0x6d2b79f5);
    value^=value<<13;value^=value>>17;value^=value<<5;*state=value;
    /* A 16x16 multiply avoids division on the 68000. Map into all positions
     * except the cursor, so a press visibly moves whenever two games exist. */
    uint16_t at=(uint16_t)(((uint32_t)(uint16_t)(value>>16)*(ui->count-1u))>>16);
    if (at>=ui->selected) at++;
    return alf_ui_select(ui,at);
}
int alf_ui_action(struct alf_ui *ui, enum alf_action action)
{
    uint16_t game=alf_ui_game(ui);
    if (ui->modal) {
        if (action==ALF_BACK || action==ALF_PLAY) { ui->modal=0;return 1; }
        return 0;
    }
    switch (action) {
    case ALF_UP: return ui->selected?alf_ui_select(ui,ui->selected-1):0;
    case ALF_DOWN: return alf_ui_select(ui,ui->selected+1);
    case ALF_PAGE_UP: return alf_ui_select(ui,ui->selected>ALF_VISIBLE_ROWS?ui->selected-ALF_VISIBLE_ROWS:0);
    case ALF_PAGE_DOWN: return ui->count?alf_ui_select(ui,ui->selected+ALF_VISIBLE_ROWS<ui->count?ui->selected+ALF_VISIBLE_ROWS:ui->count-1):0;
    case ALF_PREV_FILTER: return alf_ui_set_filter(ui,ui->filter?ui->filter-1:alf_ui_filter_count()-1);
    case ALF_NEXT_FILTER: return alf_ui_set_filter(ui,(ui->filter+1u)%alf_ui_filter_count());
    case ALF_FAVOURITE:
        if (game==ALF_NO_GAME) return 0;
        alf_games[game].favourite^=1;
        if (ui->filter==ALF_FILTER_FAVS) refresh(ui,game,ui->selected);
        return 1;
    case ALF_PLAY:
        if (game==ALF_NO_GAME) return 0;
        ui->modal=1;return 1;
    default: return 0;
    }
}
