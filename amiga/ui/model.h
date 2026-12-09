#ifndef ALF_UI_MODEL_H
#define ALF_UI_MODEL_H
#ifndef ALF_GAME_COUNT
#ifdef ALF_GOTEK_LAUNCHER
#define ALF_GAME_COUNT 1
#else
#define ALF_GAME_COUNT 8
#endif
#endif
#define ALF_VISIBLE_ROWS 6
#define ALF_NO_GAME 255
struct alf_game { const char *title, *genre, *year; unsigned char disks, category, favourite; };
/* ids maps filtered list positions to game IDs. selected and first are
 * positions in that list, not game IDs; first is the visible viewport start. */
struct alf_ui { unsigned char ids[ALF_GAME_COUNT], count, selected, first, filter, modal; };
enum alf_action { ALF_UP, ALF_DOWN, ALF_PREV_FILTER, ALF_NEXT_FILTER, ALF_FAVOURITE, ALF_PLAY, ALF_BACK };
extern struct alf_game alf_games[ALF_GAME_COUNT];
extern unsigned char alf_game_count;
void alf_ui_init(struct alf_ui *ui);
unsigned char alf_ui_game(const struct alf_ui *ui);
int alf_ui_action(struct alf_ui *ui, enum alf_action action);
int alf_ui_select(struct alf_ui *ui, unsigned char index);
#endif
