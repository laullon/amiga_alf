/* Boot-loader entry: no DOS process, Workbench or C runtime startup. */
        .text
        .globl _start
_start:
        move.l  4.w,a6
        move.l  a6,_SysBase
        move.l  a1,-(sp)                /* boot trackdisk IO request */
        jsr     _ui_main
        addq.l  #4,sp
1:      bra.s   1b
/* Exec VERTB server. A1 points to the task, signal mask and frame count. */
        .globl _alf_vblank
_alf_vblank:
        movem.l d0-d7/a0-a6,-(sp)
        move.l  a1,-(sp)
        jsr     _alf_splash_tick
        move.l  (sp)+,a1
        addq.l  #1,8(a1)
        move.l  4(a1),d0
        move.l  (a1),a1
        move.l  4.w,a6
        jsr     -324(a6)                /* exec.library Signal(task in A1, mask in D0) */
        movem.l (sp)+,d0-d7/a0-a6
        moveq   #0,d0                   /* continue the VERTB server chain */
        rts

#ifdef ALF_UI_SMOKE
/* Emulator-only probe: UAE demux command 15 enters its console debugger.
 * A0 carries the live BitMap. A1 carries elapsed PAL scanlines.
 * This function is absent from the normal UI binary. */
        .globl _alf_smoke_break
_alf_smoke_break:
        move.l  4(sp),a0
        move.l  8(sp),a1
        move.l  #15,-(sp)
        jsr     (0xf0ff60).l
        addq.l  #4,sp
        rts

/* Splash checkpoint adds the captured per-line palette in A2. */
        .globl _alf_splash_break
_alf_splash_break:
        move.l  a2,-(sp)
        move.l  8(sp),a0
        move.l  12(sp),a1
        move.l  16(sp),a2
        move.l  #15,-(sp)
        jsr     (0xf0ff60).l
        addq.l  #4,sp
        move.l  (sp)+,a2
        rts
#endif
