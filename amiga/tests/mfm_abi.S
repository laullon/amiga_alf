/* Test-only C ABI gate. No interrupts are disabled. The VBlank server must
 * preserve the same seeded registers while the kernel executes. Four argument
 * slots cover each public codec signature; unused extra slots are harmless.
 * Return 0 when callee-saved registers and SP survive, 1 otherwise.
 */
        .text
        .globl _alf_mfm_abi_check
_alf_mfm_abi_check:
        movem.l d2-d7/a2-a6,-(sp)       /* 44 bytes */
        move.l  48(sp),a0              /* callback */
        move.l  64(sp),-(sp)           /* arg 4; subsequent offsets move */
        move.l  64(sp),-(sp)           /* arg 3 */
        move.l  64(sp),-(sp)           /* arg 2 */
        move.l  64(sp),-(sp)           /* arg 1 */
        move.l  sp,.Lexpected_sp
        move.l  #0x22446622,d2
        move.l  #0x33447733,d3
        move.l  #0x44558844,d4
        move.l  #0x55669955,d5
        move.l  #0x6677aa66,d6
        move.l  #0x7788bb77,d7
        move.l  #0xa2335522,a2
        move.l  #0xa3446633,a3
        move.l  #0xa4557744,a4
        move.l  #0xa5668855,a5
        move.l  #0xa6779966,a6
        jsr     (a0)
        moveq   #1,d0
        cmp.l   .Lexpected_sp,sp
        bne.s   .Lfailed
        cmpi.l  #0x22446622,d2
        bne.s   .Lfailed
        cmpi.l  #0x33447733,d3
        bne.s   .Lfailed
        cmpi.l  #0x44558844,d4
        bne.s   .Lfailed
        cmpi.l  #0x55669955,d5
        bne.s   .Lfailed
        cmpi.l  #0x6677aa66,d6
        bne.s   .Lfailed
        cmpi.l  #0x7788bb77,d7
        bne.s   .Lfailed
        cmpa.l  #0xa2335522,a2
        bne.s   .Lfailed
        cmpa.l  #0xa3446633,a3
        bne.s   .Lfailed
        cmpa.l  #0xa4557744,a4
        bne.s   .Lfailed
        cmpa.l  #0xa5668855,a5
        bne.s   .Lfailed
        cmpa.l  #0xa6779966,a6
        bne.s   .Lfailed
        moveq   #0,d0
.Lfailed:
        move.l  .Lexpected_sp,sp
        lea     16(sp),sp
        movem.l (sp)+,d2-d7/a2-a6
        rts
        .bss
        .even
.Lexpected_sp: .space 4
