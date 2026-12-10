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
        .macro DECODE_CRC
        moveq   #0,d0
        move.b  (a0)+,d0
        moveq   #0,d1
        move.b  (a2,d0.w),d1
        lsl.w   #4,d1
        move.b  (a0)+,d0
        or.b    (a2,d0.w),d1
        move.w  d2,d0
        lsr.w   #8,d0
        eor.b   d1,d0
        add.w   d0,d0
        lsl.w   #8,d2
        move.w  (a3,d0.w),d0
        eor.w   d0,d2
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

/* Immutable lookup tables. Generated/checkable with generate_mfm_tables.py. */
#include "mfm_tables.inc"
