/* input.device supplies the event chain in A0. Bridge its register ABI to C;
 * return the unchanged chain in D0 so Intuition/system shortcuts still see it.
 * This contains no keyboard policy, randomness or UI work. */
        .text
        .globl _alf_keyboard_handler
_alf_keyboard_handler:
        movem.l d1-d7/a0-a6,-(sp)
        move.l  a0,-(sp)
        jsr     _alf_keyboard_events
        addq.l  #4,sp
        movem.l (sp)+,d1-d7/a0-a6
        rts
