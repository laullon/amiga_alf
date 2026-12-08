/* Boot-loader entry: no DOS process, Workbench or C runtime startup. */
        .text
        .globl _start
_start:
        move.l  4.w,a6
        move.l  a6,_SysBase
        jsr     _ui_main
1:      bra.s   1b
#ifdef ALF_UI_SMOKE
/* Emulator-only probe: UAE demux command 15 enters its console debugger.
 * A0 points to the live BitMap for a read-only framebuffer capture.
 * This function is absent from the normal UI binary. */
        .globl _alf_smoke_break
_alf_smoke_break:
        move.l  4(sp),a0
        move.l  #15,-(sp)
        jsr     (0xf0ff60).l
        addq.l  #4,sp
        rts
#endif
