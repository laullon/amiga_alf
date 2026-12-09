/* Amiga Hardware Reference Manual, ColdReboot sequence.
 * The two instructions that cross the reset must share one longword. */
        .text
        .globl _alf_reboot
_alf_reboot:
        movea.l 4.w,a6
        cmpi.w  #36,20(a6)              /* Exec library version */
        bcs.s   .legacy
        jmp     -726(a6)                /* ColdReboot */
.legacy:
        lea     .restart(pc),a5
        jsr     -30(a6)                 /* Supervisor */
.halt:
        bra.s   .halt
.restart:
        movea.l #0x01000000,a0          /* first address past Kickstart */
        move.l  -20(a0),d0              /* ROM size stored in its footer */
        suba.l  d0,a0
        movea.l 4(a0),a0                /* ROM reset vector */
        subq.l  #2,a0
        .p2alignw 2,0x4e71
        reset
        jmp     (a0)
