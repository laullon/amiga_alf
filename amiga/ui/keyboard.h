#ifndef ALF_KEYBOARD_H
#define ALF_KEYBOARD_H
#include <stdint.h>
struct IOStdReq;
/* Observe raw Amiga keys before Intuition filters modifier-only events.
 * Events remain in the OS chain. Only the UI task changes the selection. */
int alf_keyboard_start(struct IOStdReq *boot);
uint32_t alf_keyboard_sequence(void);
#ifdef ALF_UI_SMOKE
void alf_keyboard_test_event(unsigned int code, unsigned int qualifier);
#endif
#endif
