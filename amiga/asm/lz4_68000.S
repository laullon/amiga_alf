/* Bounded independent LZ4 blocks, plain 68000 C stack ABI (GPL-3.0-only).
 * C proves valid separate buffers, packed<=16464 and raw<=16384. Every literal,
 * offset, extended length and match is still checked here before copying.
 * D2-D7/A2-A6 preserved; D0/D1/A0/A1/CCR may change. No OS calls/IRQ masking.
 */
        .text
/* Copy a prevalidated span D3 from source to A1. Byte fallback handles odd
 * parity. Longword loads require only even alignment on the 68000. Matches
 * with offset<4 must copy forwards bytewise: a long read could consume bytes
 * not yet produced. Larger overlapping matches use sequential long moves.
 * D3<=16384, so each guarded DBRA loop fits its 16-bit counter.
 */
        .macro COPY_SPAN source, match=0
        tst.l   d3
        beq     .Lcopy_done\@
        .if \match
        cmpi.l  #4,d6
        blo     .Lcopy_bytes\@
        .endif
        move.l  \source,d0
        move.l  a1,d1
        eor.l   d1,d0
        btst    #0,d0
        bne     .Lcopy_bytes\@
        btst    #0,d1
        beq.s   .Lcopy_aligned\@
        move.b  (\source)+,(a1)+
        subq.l  #1,d3
.Lcopy_aligned\@:
        move.l  d3,d4
        lsr.l   #2,d4
        beq.s   .Lcopy_tail\@
        subq.w  #1,d4
.Lcopy_longs\@:
        move.l  (\source)+,(a1)+
        dbra    d4,.Lcopy_longs\@
.Lcopy_tail\@:
        andi.l  #3,d3
.Lcopy_bytes\@:
        tst.l   d3
        beq.s   .Lcopy_done\@
        subq.w  #1,d3
.Lcopy_byte_loop\@:
        move.b  (\source)+,(a1)+
        dbra    d3,.Lcopy_byte_loop\@
.Lcopy_done\@:
        .endm
/* int decode(src, uint32 packed, dst, uint32 raw)
 * A0=input, A1=output, A2=input end, A3=output end, A4=output base,
 * A5=match source. D2=token, D3=length, D6=offset. Stack: 44 saved bytes.
 * Return full-width 0/-1. Require exact input AND output consumption; a final
 * match without a following literal-only sequence is rejected.
 */
        .globl _alf_lz4_decode_68000
_alf_lz4_decode_68000:
        movem.l d2-d7/a2-a6,-(sp)
        move.l  48(sp),a0
        move.l  a0,a2
        adda.l  52(sp),a2
        move.l  56(sp),a1
        move.l  a1,a4
        move.l  a1,a3
        adda.l  60(sp),a3
.Lsequence:
        cmpa.l  a2,a0
        bhs     .Lbad
        moveq   #0,d2
        move.b  (a0)+,d2
        move.l  d2,d3
        lsr.w   #4,d3
        cmpi.w  #15,d3
        bne.s   .Lliterals_ready
.Lliteral_extension:
        cmpa.l  a2,a0
        bhs     .Lbad
        moveq   #0,d0
        move.b  (a0)+,d0
        add.l   d0,d3
        cmpi.l  #16384,d3
        bhi     .Lbad
        cmpi.b  #255,d0
        beq.s   .Lliteral_extension
.Lliterals_ready:
        move.l  a2,d0
        sub.l   a0,d0
        cmp.l   d0,d3
        bhi     .Lbad
        move.l  a3,d0
        sub.l   a1,d0
        cmp.l   d0,d3
        bhi     .Lbad
        COPY_SPAN a0
        cmpa.l  a2,a0
        beq     .Llast_literals
        move.l  a2,d0
        sub.l   a0,d0
        cmpi.l  #2,d0
        blo     .Lbad
        moveq   #0,d6
        move.b  (a0)+,d6
        moveq   #0,d0
        move.b  (a0)+,d0
        lsl.w   #8,d0
        or.w    d0,d6
        beq     .Lbad
        move.l  a1,d0
        sub.l   a4,d0
        cmp.l   d0,d6
        bhi     .Lbad
        move.l  a1,a5
        suba.l  d6,a5
        move.l  d2,d3
        andi.l  #15,d3
        cmpi.w  #15,d3
        bne.s   .Lmatch_ready
.Lmatch_extension:
        cmpa.l  a2,a0
        bhs     .Lbad
        moveq   #0,d0
        move.b  (a0)+,d0
        add.l   d0,d3
        cmpi.l  #16384,d3
        bhi     .Lbad
        cmpi.b  #255,d0
        beq.s   .Lmatch_extension
.Lmatch_ready:
        addq.l  #4,d3
        move.l  a3,d0
        sub.l   a1,d0
        cmp.l   d0,d3
        bhi     .Lbad
        COPY_SPAN a5,1
        bra     .Lsequence
.Llast_literals:
        cmpa.l  a3,a1
        bne.s   .Lbad
        moveq   #0,d0
        bra.s   .Lreturn
.Lbad:
        moveq   #-1,d0
.Lreturn:
        movem.l (sp)+,d2-d7/a2-a6
        rts

/* uint32 crc32(bytes, uint32 length), length<=16384. Shared immutable table
 * with the existing game fingerprint code; game verification keeps its C API.
 * Byte loads accept odd input. Guard zero before DBRA. Stack: 12 saved bytes.
 */
        .globl _alf_packed_crc32_68000
_alf_packed_crc32_68000:
        movem.l d2-d3/a2,-(sp)
        move.l  16(sp),a0
        move.l  20(sp),d3
        lea     _alf_crc32_table,a2
        moveq   #-1,d2
        tst.l   d3
        beq.s   .Lcrc_done
        subq.w  #1,d3
.Lcrc_byte:
        moveq   #0,d0
        move.b  d2,d0
        move.b  (a0)+,d1
        eor.b   d1,d0
        lsl.w   #2,d0
        move.l  (a2,d0.w),d1
        lsr.l   #8,d2
        eor.l   d1,d2
        dbra    d3,.Lcrc_byte
.Lcrc_done:
        move.l  d2,d0
        not.l   d0
        movem.l (sp)+,d2-d3/a2
        rts

/* void copy(src, dst, uint32 length), separate buffers, length<=16464.
 * Streaming C validates the span first. Reuse the alignment-safe literal
 * mover to avoid repeatedly reloading aliased structure fields per byte.
 * Stack: 8 saved bytes; D3/D4 preserved, other callee-saved regs untouched.
 */
        .globl _alf_packed_copy_68000
_alf_packed_copy_68000:
        movem.l d3-d4,-(sp)
        move.l  12(sp),a0
        move.l  16(sp),a1
        move.l  20(sp),d3
        COPY_SPAN a0
        movem.l (sp)+,d3-d4
        rts
