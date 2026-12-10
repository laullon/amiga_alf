/* FlashFloppy IBM MFM hot loops; plain 68000, GNU assembler, C stack ABI.
 * Internal entry points: C validates buffer bounds/alignment before calling.
 * No OS calls or interrupt masking. Tables/code may live in Chip or slow RAM.
 * D2-D7/A2-A6 are preserved; D0/D1/A0/A1 and condition codes may change.
 */
        .text
/* uint32_t alf_mfm_decode_data(const uint16_t *field, uint8_t *payload)
 * field: 515 aligned words (FB + 512 bytes + two CRC bytes), AFTER A1 syncs.
 * payload: 512 writable bytes, any alignment. Decode once, CRC and copy.
 * Return zero-extended CRC residual, zero on success. Output is unspecified
 * on CRC failure. D2=CRC, D3=loop, A2=nibble table, A3=CRC table.
 * Stack: four saved registers (16 bytes), no local storage.
 */
        .macro DECODE_CRC pointer=a0, crc=d2
        moveq   #0,d0
        move.b  (\pointer)+,d0
        moveq   #0,d1
        move.b  (a2,d0.w),d1
        lsl.w   #4,d1
        move.b  (\pointer)+,d0
        or.b    (a2,d0.w),d1
        move.w  \crc,d0
        lsr.w   #8,d0
        eor.b   d1,d0
        add.w   d0,d0
        lsl.w   #8,\crc
        move.w  (a3,d0.w),d0
        eor.w   d0,\crc
        .endm
        .globl _alf_mfm_decode_data
_alf_mfm_decode_data:
        movem.l d2-d3/a2-a3,-(sp)
        move.l  20(sp),a0
        move.l  24(sp),a1
        lea     .Lnibbles(pc),a2
        lea     .Lcrc16(pc),a3
        move.w  #0xcdb4,d2             /* CRC(FFFF, A1 A1 A1) */
        DECODE_CRC                     /* FB mark contributes to CRC only */
        move.w  #511,d3
.Ldecode_payload:
        DECODE_CRC
        move.b  d1,(a1)+
        dbra    d3,.Ldecode_payload
        DECODE_CRC                     /* CRC high */
        DECODE_CRC                     /* CRC low */
        moveq   #0,d0
        move.w  d2,d0
        movem.l (sp)+,d2-d3/a2-a3
        rts

/* void alf_mfm_encode_command(uint16_t *words, const uint8_t *payload)
 * Exactly 535 aligned output words, 512 readable payload bytes (odd allowed).
 * D2=CRC low byte, D6=CRC high byte (both zero extended), D1=scratch;
 * D3=previous encoded word, D4=scratch, D5=loop;
 * A2=encoding table, A3/A4=CRC high/low byte tables. Splitting the CRC
 * avoids two expensive eight-bit shifts per byte on a 68000.
 * Save once for the entire command (32 stack bytes).
 * Table assumes previous data bit zero; bit 15 clears when previous bit one.
 */
        .macro ENCODE_BYTE
        move.w  d0,d4
        add.w   d4,d4
        move.w  (a2,d4.w),d4
        btst    #0,d3
        beq.s   .Lprev_zero\@
        bclr    #15,d4
.Lprev_zero\@:
        move.w  d4,(a1)+
        move.w  d4,d3
        .endm
        .globl _alf_mfm_encode_command
_alf_mfm_encode_command:
        movem.l d2-d6/a2-a4,-(sp)
        move.l  36(sp),a1
        move.l  40(sp),a0
        lea     .Lencode(pc),a2
        lea     .Lcrc_hi(pc),a3
        lea     .Lcrc_lo(pc),a4
        moveq   #11,d5
.Lgap:  move.w  #0xaaaa,(a1)+
        dbra    d5,.Lgap
        move.w  #0x4489,(a1)+
        move.w  #0x4489,(a1)+
        move.w  #0x4489,(a1)+
        move.w  #0x2aa9,(a1)+          /* named-sector mark 01, prev bit 1 */
        move.w  #0x2aaa,(a1)+          /* sector zero, prev bit 1 */
        moveq   #0,d3                  /* final bit of sector zero */
        moveq   #0x66,d2               /* CRC(FFFF, A1 A1 A1 01 00) = B466 */
        moveq   #0,d6
        move.b  #0xb4,d6
        moveq   #0,d1
        move.w  #511,d5
.Lencode_payload:
        moveq   #0,d0
        move.b  (a0)+,d0
        eor.b   d0,d6
        move.b  (a3,d6.w),d1
        eor.b   d2,d1
        move.b  (a4,d6.w),d2
        move.b  d1,d6
        ENCODE_BYTE
        dbra    d5,.Lencode_payload
        moveq   #0,d0
        move.b  d6,d0
        ENCODE_BYTE
        moveq   #0,d0
        move.b  d2,d0
        ENCODE_BYTE
        moveq   #3,d5
.Ltrailer:
        moveq   #0x4e,d0
        ENCODE_BYTE
        dbra    d5,.Ltrailer
        movem.l (sp)+,d2-d6/a2-a4
        rts

/* const uint16_t *alf_mfm_find_field(words, uint32_t count,
 *                                    uint32_t sector, size_t *position)
 * Internal preconditions: even-aligned words, position<=count, sector<=255,
 * count<=UINT32_MAX/2. All field and end-of-buffer checks are performed here.
 * Return the bounded FB mark after a matching valid ID, or NULL. On success
 * store mark+1 (word offset) for a retry; failure leaves position unchanged.
 * CRC/data/status interpretation remains outside this finder.
 *
 * A0=current word, A1=temporary ID pointer, A2/A3=decode/CRC tables,
 * A4=after matching ID (zero means none), A5=original base, A6=position.
 * D2=requested data-bit pattern, D3=remaining words, D5=ID CRC,
 * D6/D7=bounded DBEQ chunk state. Stack: 44 saved bytes, no locals.
 * DBEQ scans at most 65,536 eligible words per chunk; the longword remainder
 * permits larger captures without truncating counts. No read crosses count.
 */
        .globl _alf_mfm_find_field
_alf_mfm_find_field:
        movem.l d2-d7/a2-a6,-(sp)
        move.l  48(sp),a5
        move.l  52(sp),d3
        move.l  60(sp),a6
        move.l  (a6),d0
        sub.l   d0,d3
        bcs     .Lscan_fail
        add.l   d0,d0
        move.l  a5,a0
        adda.l  d0,a0
        move.l  56(sp),d2
        add.w   d2,d2
        lea     .Lencode(pc),a1
        move.w  (a1,d2.w),d2
        andi.w  #0x5555,d2
        lea     .Lnibbles(pc),a2
        lea     .Lcrc16(pc),a3
        suba.l  a4,a4
.Lscan_search:
        cmpi.l  #4,d3
        blo     .Lscan_fail
        move.l  d3,d6
        subq.l  #3,d6                 /* eligible first sync words */
        cmpi.l  #65536,d6
        bls.s   .Lscan_chunk
        move.l  #65536,d6
.Lscan_chunk:
        move.l  d6,d7
        subq.w  #1,d6                 /* nonzero chunk, including 65536 */
.Lscan_words:
        cmpi.w  #0x4489,(a0)+
        dbeq    d6,.Lscan_words
        beq.s   .Lscan_candidate
        sub.l   d7,d3
        bra.s   .Lscan_search
.Lscan_candidate:
        moveq   #0,d0
        move.w  d6,d0                 /* remaining low-word loop count */
        sub.l   d0,d7                 /* words actually consumed */
        sub.l   d7,d3
        cmpi.w  #0x4489,(a0)
        bne.s   .Lscan_search
        cmpi.w  #0x4489,2(a0)
        bne.s   .Lscan_search
        addq.l  #4,a0                 /* three syncs consumed: now mark */
        subq.l  #2,d3
        move.w  (a0),d0
        andi.w  #0x5555,d0            /* clock bits are not payload bits */
        cmpi.w  #0x5554,d0            /* FE ID address mark */
        beq.s   .Lscan_id
        cmpi.w  #0x5545,d0            /* FB data address mark */
        bne     .Lscan_advance
        move.l  a4,d0
        beq     .Lscan_advance
        move.l  a0,d0
        sub.l   a4,d0
        bcs     .Lscan_advance
        cmpi.l  #128,d0               /* <=64 words after the ID */
        bhi     .Lscan_advance
        cmpi.l  #515,d3               /* mark + payload + received CRC */
        blo     .Lscan_advance
        move.l  a0,d1
        sub.l   a5,d1
        lsr.l   #1,d1
        addq.l  #1,d1
        move.l  d1,(a6)
        move.l  a0,d0
        bra     .Lscan_return
.Lscan_id:
        suba.l  a4,a4                 /* every FE invalidates older ID */
        cmpi.l  #7,d3
        blo     .Lscan_advance
        move.w  2(a0),d0
        andi.w  #0x5555,d0
        cmpi.w  #0x5555,d0            /* cylinder 255 */
        bne.s   .Lscan_advance
        move.w  4(a0),d0
        andi.w  #0x5555,d0            /* head zero */
        bne.s   .Lscan_advance
        move.w  6(a0),d0
        andi.w  #0x5555,d0
        cmp.w   d2,d0
        bne.s   .Lscan_advance
        move.w  8(a0),d0
        andi.w  #0x5555,d0
        cmpi.w  #4,d0                 /* size code 2 = 512 bytes */
        bne.s   .Lscan_advance
        move.l  a0,a1
        move.w  #0xcdb4,d5            /* CRC after A1 A1 A1 */
        moveq   #6,d6
.Lscan_id_crc:
        DECODE_CRC a1,d5
        dbra    d6,.Lscan_id_crc
        tst.w   d5
        bne.s   .Lscan_advance
        move.l  a1,a4
.Lscan_advance:
        addq.l  #2,a0                 /* preserve overlap/rejection rules */
        subq.l  #1,d3
        bra     .Lscan_search
.Lscan_fail:
        moveq   #0,d0
.Lscan_return:
        movem.l (sp)+,d2-d7/a2-a6
        rts

/* Immutable lookup tables. Generated/checkable with generate_mfm_tables.py. */
#include "mfm_tables.inc"
