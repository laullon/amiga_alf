#include "model.h"
struct alf_game alf_games[ALF_GAME_COUNT];
uint16_t alf_game_count;
uint16_t alf_ui_game(const struct alf_ui *ui)
{
    return ui->count ? ui->ids[ui->selected] : ALF_NO_GAME;
}
static void reveal_selection(struct alf_ui *ui)
{
    if (ui->selected < ui->first)
        ui->first = ui->selected;
    else if (ui->selected >= ui->first + ALF_VISIBLE_ROWS)
        ui->first = ui->selected - ALF_VISIBLE_ROWS + 1;
}
static void refresh(struct alf_ui *ui, uint16_t keep)
{
    uint16_t i;
    ui->count = 0;
    ui->selected = 0;
    ui->first = 0;
    for (i = 0; i < alf_game_count; i++) {
        if (ui->filter == 0 || (ui->filter == 3 && alf_games[i].favourite)
            || (ui->filter != 3 && alf_games[i].category == ui->filter)) {
            if (i == keep) ui->selected = ui->count;
            ui->ids[ui->count++] = i;
        }
    }
    reveal_selection(ui);
}
void alf_ui_init(struct alf_ui *ui)
{
    ui->filter = ui->modal = 0;
    refresh(ui, ALF_NO_GAME);
}
int alf_ui_select(struct alf_ui *ui, uint16_t index)
{
    if (ui->modal || index >= ui->count || index == ui->selected) return 0;
    ui->selected = index;
    reveal_selection(ui);
    return 1;
}
int alf_ui_action(struct alf_ui *ui, enum alf_action action)
{
    uint16_t game = alf_ui_game(ui);
    if (ui->modal) {
        if (action == ALF_BACK || action == ALF_PLAY) { ui->modal = 0; return 1; }
        return 0;
    }
    switch (action) {
    case ALF_UP:
        return ui->selected ? alf_ui_select(ui, ui->selected - 1) : 0;
    case ALF_DOWN:
        return alf_ui_select(ui, ui->selected + 1);
    case ALF_PAGE_UP:
        return alf_ui_select(ui, ui->selected > ALF_VISIBLE_ROWS ? ui->selected - ALF_VISIBLE_ROWS : 0);
    case ALF_PAGE_DOWN:
        return ui->count ? alf_ui_select(ui, ui->selected + ALF_VISIBLE_ROWS < ui->count
            ? ui->selected + ALF_VISIBLE_ROWS : ui->count - 1) : 0;
    case ALF_PREV_FILTER: ui->filter = (ui->filter + 3) & 3; break;
    case ALF_NEXT_FILTER: ui->filter = (ui->filter + 1) & 3; break;
    case ALF_FAVOURITE:
        if (game == ALF_NO_GAME) return 0;
        alf_games[game].favourite ^= 1;
        if (ui->filter != 3) return 1;
        break;
    case ALF_PLAY:
        if (game == ALF_NO_GAME) return 0;
        ui->modal = 1;
        return 1;
    default: return 0;
    }
    refresh(ui, game);
    return 1;
}
