#include "model.h"
#include <assert.h>
static void invariant(const struct alf_ui *ui)
{
    unsigned int i, j;
    assert(ui->count <= ALF_GAME_COUNT && ui->filter < 4);
    assert(!ui->count || ui->selected < ui->count);
    assert(ui->first <= ui->selected && ui->selected < ui->first + ALF_VISIBLE_ROWS);
    for (i = 0; i < ui->count; i++) {
        unsigned int id = ui->ids[i];
        assert(id < ALF_GAME_COUNT);
        assert(ui->filter == 0 || (ui->filter == 3 && alf_games[id].favourite)
            || (ui->filter < 3 && ui->filter == alf_games[id].category));
        for (j = 0; j < i; j++) assert(ui->ids[j] != id);
    }
}
int main(void)
{
    struct alf_ui ui;
    unsigned int i, seed = 42;
    alf_ui_init(&ui);
    assert(ui.count == 8 && alf_ui_game(&ui) == 0);
    assert(!alf_ui_action(&ui, ALF_UP));
    for (i = 0; i < 20; i++) alf_ui_action(&ui, ALF_DOWN);
    assert(ui.selected == 7 && alf_ui_game(&ui) == 7);
    assert(ui.first == 2);
    assert(alf_ui_action(&ui, ALF_UP) && ui.first == 2);
    assert(alf_ui_action(&ui, ALF_FAVOURITE) && ui.first == 2 && ui.selected == 6);
    assert(alf_ui_action(&ui, ALF_FAVOURITE));
    assert(alf_ui_select(&ui, 1) && ui.first == 1);
    assert(alf_ui_select(&ui, 7) && ui.first == 2);
    assert(!alf_ui_select(&ui, 8));
    alf_ui_action(&ui, ALF_PLAY);
    assert(ui.modal && !alf_ui_action(&ui, ALF_DOWN));
    assert(!alf_ui_select(&ui, 0));
    alf_ui_action(&ui, ALF_BACK);
    assert(!ui.modal);
    alf_ui_action(&ui, ALF_NEXT_FILTER);
    assert(ui.filter == 1 && ui.count == 3);
    alf_ui_action(&ui, ALF_NEXT_FILTER);
    assert(ui.filter == 2 && ui.count == 2);
    alf_ui_action(&ui, ALF_NEXT_FILTER);
    assert(ui.filter == 3 && ui.count == 1 && alf_ui_game(&ui) == 0);
    alf_ui_action(&ui, ALF_FAVOURITE);
    assert(ui.count == 0 && alf_ui_game(&ui) == ALF_NO_GAME);
    assert(!alf_ui_action(&ui, ALF_PLAY) && !ui.modal);
    alf_ui_action(&ui, ALF_NEXT_FILTER);
    assert(ui.count == 8 && ui.selected == 0);
    alf_ui_action(&ui, ALF_FAVOURITE);
    assert(alf_games[0].favourite);
    for (i = 0; i < 20000; i++) {
        seed = seed * 1664525u + 1013904223u;
        alf_ui_action(&ui, (enum alf_action)((seed >> 16) % 7));
        invariant(&ui);
    }
    return 0;
}
