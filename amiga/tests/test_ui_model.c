#include "model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void invariant(const struct alf_ui *ui)
{
    assert(ui->count<=ALF_GAME_COUNT && ui->filter<alf_ui_filter_count());
    assert(!ui->count || ui->selected<ui->count);
    assert(ui->first<=ui->selected && ui->selected<ui->first+ALF_VISIBLE_ROWS);
    for (unsigned int i=0;i<ui->count;i++) {
        unsigned int id=ui->ids[i];assert(id<alf_game_count);
        assert(ui->filter==ALF_FILTER_ALL || (ui->filter==ALF_FILTER_FAVS?
            alf_games[id].favourite:alf_games[id].category==ui->filter));
        if(i) assert(ui->ids[i-1]<id);
    }
    unsigned int genres = alf_ui_filter_count() - 2;
    struct alf_tabs tabs;
    alf_ui_tabs(ui, &tabs);
    assert(tabs.count <= ALF_TAB_MAX_VISIBLE && (!genres || tabs.count));
    assert(tabs.end == ui->genre_first + tabs.count && tabs.end <= genres);
    assert(tabs.left == (ui->genre_first != 0) && tabs.right == (tabs.end < genres));
    unsigned int x = ALF_TAB_BEGIN;
    for (unsigned int i=0; i<tabs.count; i++) {
        const struct alf_tab *tab = &tabs.items[i];
        assert(tab->filter == ui->genre_first + i + 2);
        assert(tab->x == x && tab->width == strlen(alf_ui_filter_name(tab->filter))*6 + 8);
        x += tab->width + 2;
        assert(x <= ALF_TAB_END);
    }
    if (tabs.right) assert(x + strlen(alf_ui_filter_name(tabs.end+2))*6 + 10 > ALF_TAB_END);
}
static void keyboard_navigation(void)
{
    const char *titles[]={"Alpha","beta","Another","42 Games","Beta Two","Zulu","Bravo","Final"};
    const char *genres[]={"ACTION","RACING","ACTION","RACING","RACING","ACTION","RACING","ACTION"};
    struct alf_ui test;alf_game_count=8;
    for (unsigned int i=0;i<8;i++) {
        alf_games[i].title=titles[i];alf_games[i].genre=genres[i];alf_games[i].favourite=i==1||i==4;
    }
    alf_ui_init(&test);assert(alf_ui_jump(&test,'b') && alf_ui_game(&test)==1);
    assert(alf_ui_jump(&test,'B') && alf_ui_game(&test)==4);
    assert(alf_ui_jump(&test,'b') && alf_ui_game(&test)==6);
    assert(alf_ui_jump(&test,'B') && alf_ui_game(&test)==1); /* wrap */
    assert(alf_ui_jump(&test,'4') && alf_ui_game(&test)==3);
    assert(alf_ui_jump(&test,'z') && alf_ui_game(&test)==5);
    assert(!alf_ui_jump(&test,'z') && !alf_ui_jump(&test,'X') && !alf_ui_jump(&test,' '));
    assert(alf_ui_jump(&test,'F') && alf_ui_game(&test)==7 && !alf_games[7].favourite);
    uint16_t racing=alf_games[1].category;alf_ui_set_filter(&test,racing);
    assert(!alf_ui_jump(&test,'A') && test.filter==racing);
    alf_ui_set_filter(&test,ALF_FILTER_FAVS);
    assert(test.count==2 && alf_ui_jump(&test,'b') && alf_ui_game(&test)==4);
    assert(alf_ui_jump(&test,'b') && alf_ui_game(&test)==1);
    uint32_t random=0;
    for (unsigned int i=0;i<100;i++) {
        uint16_t previous=alf_ui_game(&test);
        assert(alf_ui_random(&test,&random) && alf_ui_game(&test)!=previous);
        assert(test.filter==ALF_FILTER_FAVS && test.count==2 && !test.modal);invariant(&test);
    }
    alf_ui_set_filter(&test,0);unsigned int seen=0;
    for (unsigned int i=0;i<1000;i++) {
        uint16_t previous=alf_ui_game(&test);
        assert(alf_ui_random(&test,&random) && alf_ui_game(&test)!=previous);
        seen|=1u<<alf_ui_game(&test);invariant(&test);
    }
    assert(seen==255); /* Every game is reachable; this is not a PRNG proof. */
    uint16_t selected=alf_ui_game(&test);alf_ui_action(&test,ALF_PLAY);
    uint32_t state=random;assert(!alf_ui_jump(&test,'a') && !alf_ui_random(&test,&random));
    assert(alf_ui_game(&test)==selected && random==state && test.modal);
    alf_ui_action(&test,ALF_BACK);alf_game_count=1;alf_ui_init(&test);
    assert(!alf_ui_random(&test,&random) && !alf_ui_jump(&test,'a'));
    alf_game_count=0;alf_ui_init(&test);
    assert(!alf_ui_random(&test,&random) && !alf_ui_jump(&test,'b'));
}
static void horizontal_filters(void)
{
    static const char *names[] = {"A","ADVENTURE","B","C","D","E","F","G","H","I",
                                  "J","K","L","M","N","O","P","PLATFORM","STRATEGY"};
    struct alf_ui ui;
    struct alf_tabs tabs;
    alf_game_count = sizeof(names)/sizeof(names[0]);
    for (unsigned int i=0; i<alf_game_count; i++) alf_games[i].genre = names[i];
    alf_ui_init(&ui);
    assert(!alf_ui_scroll_categories(&ui,-1) && !alf_ui_scroll_categories(&ui,0));
    for (unsigned int pass=0; pass<2; pass++) {
        for (unsigned int i=0; i<alf_ui_filter_count(); i++) {
            assert(alf_ui_action(&ui,pass ? ALF_PREV_FILTER : ALF_NEXT_FILTER));
            invariant(&ui);
            alf_ui_tabs(&ui,&tabs);
            if (ui.filter >= 2) assert(ui.filter >= ui.genre_first+2 && ui.filter < tabs.end+2);
        }
        assert(ui.filter == ALF_FILTER_ALL && !ui.genre_first);
    }
    assert(alf_ui_set_filter(&ui,2));
    assert(alf_ui_scroll_categories(&ui,1) && ui.filter==2 && alf_ui_game(&ui)==0);
    assert(alf_ui_set_filter(&ui,2) && ui.genre_first==0);
    assert(alf_ui_scroll_categories(&ui,1) && alf_ui_scroll_categories(&ui,1));
    alf_ui_tabs(&ui,&tabs);
    assert(tabs.count==ALF_TAB_MAX_VISIBLE);
    invariant(&ui);
}
int main(void)
{
    keyboard_navigation();
    horizontal_filters();
    struct alf_ui ui;
    const char *names[]={"ACTION","RACING","ADVENTURE","PUZZLE","SPORT","ADVENTURE","SPORT","RACING"};
    alf_game_count=8;
    for(unsigned int i=0;i<8;i++) { alf_games[i].genre=names[i];alf_games[i].favourite=i==0; }
    alf_ui_init(&ui);assert(ui.count==8 && alf_ui_game(&ui)==0 && alf_ui_filter_count()==7);
    assert(!strcmp(alf_ui_filter_name(0),"ALL") && !strcmp(alf_ui_filter_name(1),"FAVS"));
    assert(!strcmp(alf_ui_filter_name(2),"ACTION") && !strcmp(alf_ui_filter_name(3),"ADVENTURE"));
    assert(!alf_ui_action(&ui,ALF_UP));
    for(unsigned int i=0;i<20;i++) alf_ui_action(&ui,ALF_DOWN);
    assert(ui.selected==7 && ui.first==0);
    assert(alf_ui_action(&ui,ALF_UP) && ui.first==0);
    assert(alf_ui_action(&ui,ALF_FAVOURITE) && ui.selected==6 && ui.first==0);
    assert(alf_ui_action(&ui,ALF_FAVOURITE));
    assert(alf_ui_select(&ui,1) && ui.first==0);
    assert(alf_ui_select(&ui,7) && ui.first==0 && !alf_ui_select(&ui,8));
    alf_ui_action(&ui,ALF_PLAY);assert(ui.modal && !alf_ui_action(&ui,ALF_DOWN));
    assert(!alf_ui_select(&ui,0) && !alf_ui_scroll_categories(&ui,1));
    alf_ui_action(&ui,ALF_BACK);assert(!ui.modal);
    assert(alf_ui_set_filter(&ui,5) && ui.count==2); /* RACING */
    assert(alf_ui_set_filter(&ui,3) && ui.count==2); /* ADVENTURE */
    assert(alf_ui_set_filter(&ui,1) && ui.count==1 && alf_ui_game(&ui)==0);
    alf_ui_action(&ui,ALF_FAVOURITE);assert(!ui.count && alf_ui_game(&ui)==ALF_NO_GAME);
    assert(!alf_ui_action(&ui,ALF_PLAY));
    alf_ui_set_filter(&ui,0);
    alf_games[1].favourite=alf_games[3].favourite=alf_games[5].favourite=1;
    alf_ui_set_filter(&ui,1);alf_ui_select(&ui,1);
    alf_ui_action(&ui,ALF_FAVOURITE);assert(ui.selected==1 && alf_ui_game(&ui)==5);
    alf_ui_action(&ui,ALF_FAVOURITE);assert(ui.selected==0 && alf_ui_game(&ui)==1);
    unsigned int seed=42;
    for(unsigned int i=0;i<20000;i++) {
        seed=seed*1664525u+1013904223u;
        alf_ui_action(&ui,(enum alf_action)((seed>>16)%9));invariant(&ui);
    }
    /* Every catalog entry may have its own genre, well beyond byte IDs. */
    static char genres[ALF_GAME_COUNT][10];alf_game_count=ALF_GAME_COUNT;
    for(unsigned int i=0;i<alf_game_count;i++) {
        unsigned int n=ALF_GAME_COUNT-1-i;
        strcpy(genres[i],"GENREAAAA");
        for(unsigned int j=0;j<4;j++) { genres[i][8-j]=(char)('A'+n%26);n/=26; }
        alf_games[i].genre=genres[i];alf_games[i].favourite=0;
    }
    alf_ui_init(&ui);assert(alf_ui_filter_count()==ALF_GAME_COUNT+2);
    for(unsigned int i=2;i<alf_ui_filter_count();i++) {
        alf_ui_set_filter(&ui,(uint16_t)i);assert(ui.count==1);
        if(i>2) assert(strcmp(alf_ui_filter_name(i-1),alf_ui_filter_name(i))<0);
        struct alf_tabs tabs;alf_ui_tabs(&ui,&tabs);
        assert(i>=ui.genre_first+2u && i<tabs.end+2u);invariant(&ui);
    }
    assert(ui.filter>255 && ui.genre_first>255);
    alf_ui_action(&ui,ALF_NEXT_FILTER);assert(ui.filter==0);
    alf_ui_action(&ui,ALF_PREV_FILTER);assert(ui.filter==ALF_GAME_COUNT+1);
    alf_ui_set_filter(&ui,0);assert(alf_ui_select(&ui,4095));
    alf_ui_action(&ui,ALF_FAVOURITE);alf_ui_set_filter(&ui,1);
    assert(ui.count==1 && alf_ui_game(&ui)==4095);
    alf_ui_set_filter(&ui,0);alf_ui_select(&ui,255);alf_ui_action(&ui,ALF_DOWN);
    assert(alf_ui_game(&ui)==256);alf_ui_action(&ui,ALF_PAGE_DOWN);assert(alf_ui_game(&ui)==256+ALF_VISIBLE_ROWS && ui.first==257);
    alf_ui_action(&ui,ALF_PAGE_UP);assert(alf_ui_game(&ui)==256);
    alf_ui_select(&ui,4094);alf_ui_action(&ui,ALF_PAGE_DOWN);assert(alf_ui_game(&ui)==4095);
    alf_games[4095].title="Terminal Game";alf_ui_select(&ui,0);
    assert(alf_ui_jump(&ui,'t') && alf_ui_game(&ui)==4095);
    uint32_t random_state=123;unsigned int beyond_byte=0;
    for (unsigned int attempt=0;attempt<100;attempt++) {
        uint16_t before=alf_ui_game(&ui);assert(alf_ui_random(&ui,&random_state));
        assert(alf_ui_game(&ui)!=before && alf_ui_game(&ui)<4096);
        if (alf_ui_game(&ui)>255) beyond_byte++;
    }
    assert(beyond_byte);
    /* Scrolling genres never refilters or moves the current game. */
    uint16_t selected=alf_ui_game(&ui);
    unsigned int steps=0;while(alf_ui_scroll_categories(&ui,1)) { steps++;invariant(&ui); }
    assert(steps>4000 && alf_ui_game(&ui)==selected);
    while(alf_ui_scroll_categories(&ui,-1)) invariant(&ui);
    assert(!ui.genre_first && alf_ui_game(&ui)==selected);
    alf_game_count=0;alf_ui_init(&ui);assert(alf_ui_filter_count()==2 && !ui.count);
    assert(!alf_ui_scroll_categories(&ui,1));invariant(&ui);
    puts("Verified letter cycling, filtered random selection, 4096 categories and UI invariants");return 0;
}
