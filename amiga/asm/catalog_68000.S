/* Bounded ALF3 field loops, plain 68000 C stack ABI. No OS calls or global
 * mutable state. D2-D7/A2-A6 preserved, D0/D1/A0/A1/CCR may change. These
 * routines are internal; the C grammar supplies valid pointers and small
 * limits. Each routine still checks its complete input/output range.
 * Cursor is advanced only on success; ignore partial output after failure.
 */
        .text
/* int field(cursor**, end, out, shape)
 * shape = maximum length (high word), ASCII class mask (next byte), separator.
 * maximum <=23. The output has maximum+1 bytes, including NUL. Empty fields
 * are allowed here; the C grammar enforces which fields must be nonempty.
 * Return length or -1. A0=input, A1=end, A2=out, A3=cursor, A4=class table;
 * D2=mask, D3=separator, D4=remaining output capacity, D5=length.
 * Stack: 28 saved bytes. All character loads use a zero-extended byte index.
 */
        .globl _alf_catalog_field_68000
_alf_catalog_field_68000:
        movem.l d2-d5/a2-a4,-(sp)
        move.l  32(sp),a3
        move.l  (a3),a0
        move.l  36(sp),a1
        move.l  40(sp),a2
        move.l  44(sp),d2
        move.l  d2,d3
        move.l  d2,d4
        swap    d4
        lsr.w   #8,d2
        moveq   #0,d5
        lea     _alf_catalog_character_flags,a4
.Lfield_byte:
        cmpa.l  a1,a0
        bhs.s   .Lfield_bad
        moveq   #0,d0
        move.b  (a0)+,d0
        cmp.b   d3,d0
        beq.s   .Lfield_done
        tst.w   d4
        beq.s   .Lfield_bad
        move.b  (a4,d0.w),d1
        and.b   d2,d1
        beq.s   .Lfield_bad
        move.b  d0,(a2)+
        subq.w  #1,d4
        addq.w  #1,d5
        bra.s   .Lfield_byte
.Lfield_done:
        clr.b   (a2)
        move.l  a0,(a3)
        moveq   #0,d0
        move.w  d5,d0
        bra.s   .Lfield_return
.Lfield_bad:
        moveq   #-1,d0
.Lfield_return:
        movem.l (sp)+,d2-d5/a2-a4
        rts

/* int decimal(cursor**, end, uint32 maximum, uint32 *out)
 * maximum <=1759, mandatory one or more digits followed by '|'. Leading
 * zeroes are allowed. The previous value is <=maximum before multiplication,
 * so value*10+digit cannot overflow 32 bits. Return 1/0, not the parsed value.
 * A0=input, A1=end, A2=cursor, A3=out; D2=value, D3=maximum, D4=digits seen.
 * Stack: 20 saved bytes. Bound every read, including the final separator.
 */
        .globl _alf_catalog_decimal_68000
_alf_catalog_decimal_68000:
        movem.l d2-d4/a2-a3,-(sp)
        move.l  24(sp),a2
        move.l  (a2),a0
        move.l  28(sp),a1
        move.l  32(sp),d3
        move.l  36(sp),a3
        moveq   #0,d2
        moveq   #0,d4
.Ldecimal_byte:
        cmpa.l  a1,a0
        bhs.s   .Ldecimal_bad
        moveq   #0,d0
        move.b  (a0)+,d0
        cmpi.b  #124,d0
        beq.s   .Ldecimal_done
        subi.b  #48,d0
        cmpi.b  #9,d0
        bhi.s   .Ldecimal_bad
        move.l  d2,d1
        lsl.l   #2,d2
        add.l   d1,d2
        add.l   d2,d2
        add.l   d0,d2
        cmp.l   d3,d2
        bhi.s   .Ldecimal_bad
        moveq   #1,d4
        bra.s   .Ldecimal_byte
.Ldecimal_done:
        tst.l   d4
        beq.s   .Ldecimal_bad
        move.l  a0,(a2)
        move.l  d2,(a3)
        moveq   #1,d0
        bra.s   .Ldecimal_return
.Ldecimal_bad:
        moveq   #0,d0
.Ldecimal_return:
        movem.l (sp)+,d2-d4/a2-a3
        rts

/* int crc(text, uint32 *out)
 * C proves nine readable bytes: eight ASCII hex digits then '|'. Return 1/0;
 * FFFFFFFF is a valid checksum and is never confused with an error return.
 * D2=accumulator, D3=fixed loop, A2=hex table. Stack: 12 saved bytes.
 */
        .globl _alf_catalog_crc_68000
_alf_catalog_crc_68000:
        movem.l d2-d3/a2,-(sp)
        move.l  16(sp),a0
        lea     _alf_catalog_hex_digits,a2
        moveq   #0,d2
        moveq   #7,d3
.Lhex_byte:
        moveq   #0,d0
        move.b  (a0)+,d0
        move.b  (a2,d0.w),d0
        cmpi.b  #255,d0
        beq.s   .Lhex_bad
        lsl.l   #4,d2
        or.b    d0,d2
        dbra    d3,.Lhex_byte
        cmpi.b  #124,(a0)
        bne.s   .Lhex_bad
        move.l  20(sp),a1
        move.l  d2,(a1)
        moveq   #1,d0
        bra.s   .Lhex_return
.Lhex_bad:
        moveq   #0,d0
.Lhex_return:
        movem.l (sp)+,d2-d3/a2
        rts

/* const uint8_t *find_lf(bytes, uint32 length)
 * Return the first LF or bytes+length; no read at/after the returned end.
 * D2/D3 are saved once. Chunking retains the full 32-bit length even though
 * DBEQ's loop counter is 16-bit. Byte loads accept odd input addresses.
 */
        .globl _alf_catalog_find_lf_68000
_alf_catalog_find_lf_68000:
        movem.l d2-d3,-(sp)
        move.l  12(sp),a0
        move.l  16(sp),d0
.Llf_chunk:
        tst.l   d0
        beq.s   .Llf_done
        move.l  d0,d2
        cmpi.l  #65536,d2
        bls.s   .Llf_count
        move.l  #65536,d2
.Llf_count:
        move.l  d2,d3
        subq.w  #1,d2
.Llf_scan:
        cmpi.b  #10,(a0)+
        dbeq    d2,.Llf_scan
        beq.s   .Llf_found
        sub.l   d3,d0
        bra.s   .Llf_chunk
.Llf_found:
        subq.l  #1,a0
.Llf_done:
        move.l  a0,d0
        movem.l (sp)+,d2-d3
        rts
