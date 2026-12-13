#ifndef ALF_SPLASH_H
#define ALF_SPLASH_H
#include <intuition/screens.h>
#include <graphics/rastport.h>

/* The VBlank callback never calls OS services or starts disk/blitter DMA. */
#define ALF_BANNER_HEIGHT 80
void alf_draw_banner(struct Screen *screen);
void alf_banner_end(void);
int alf_splash_begin(struct Screen *screen, struct RastPort *port);
void alf_splash_tick(void);
void alf_splash_status(const char *text);
/* Task-context feedback. total==0 means unknown: show games found, without a
 * fabricated percentage. Cached reads supply their descriptor's exact count. */
void alf_splash_progress(unsigned int games,unsigned int total);
void alf_splash_end(void);
#ifdef ALF_UI_SMOKE
UWORD *alf_splash_capture_palette(void);
#endif
#endif
