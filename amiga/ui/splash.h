#ifndef ALF_SPLASH_H
#define ALF_SPLASH_H
#include <intuition/screens.h>
#include <graphics/rastport.h>

/* The VBlank callback never calls OS services or starts disk/blitter DMA. */
int alf_splash_begin(struct Screen *screen, struct RastPort *port);
void alf_splash_tick(void);
void alf_splash_status(const char *text);
void alf_splash_end(void);
#ifdef ALF_UI_SMOKE
UWORD *alf_splash_capture_palette(void);
#endif
#endif
