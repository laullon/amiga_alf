#ifndef ALF_KEYBOARD_H
#define ALF_KEYBOARD_H
#include <stdint.h>
struct IOStdReq;
/* Observe raw Amiga keys independently of Intuition modifier delivery.
 * Events remain in the OS chain. Only the UI task changes the selection. */
int alf_keyboard_start(struct IOStdReq *boot);
uint32_t alf_keyboard_sequence(void);
/* Translate a raw key using the ROM/default keymap, including copied dead-key
 * context. Return one byte, or -1 for no character/multi-byte sequences. */
int alf_keyboard_character(unsigned int code, unsigned int qualifier, void *previous);
#ifdef ALF_UI_SMOKE
void alf_keyboard_test_event(unsigned int code, unsigned int qualifier);
#endif
#endif
