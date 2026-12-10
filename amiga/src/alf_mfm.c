/* Portable IBM MFM fields used by FlashFloppy Direct Access. This is not
 * the Amiga odd/even sector format used for ordinary ADF track reads.
 * Paula captures aligned words; this decoder extracts data bits and checks
 * field CRCs before handing a sector to the payload codec. */
#include "alf_mfm.h"

#ifndef ALF_MFM_68000
static uint8_t mfm_byte(uint16_t word)
{
    /* IBM MFM interleaves clock and data, starting with a clock bit. */
    word &= 0x5555u;
    word = (word | (word >> 1)) & 0x3333u;
    word = (word | (word >> 2)) & 0x0f0fu;
    return (uint8_t)(word | (word >> 4));
}

static uint16_t crc_byte(uint16_t crc, uint8_t byte)
{
    unsigned int bit;
    crc ^= (uint16_t)byte << 8;
    for (bit = 0; bit < 8; bit++)
        crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000u) ? 0x1021u : 0));
    return crc;
}

static uint16_t field_crc(const uint16_t *field, size_t count)
{
    uint16_t crc = 0xffffu;
    int sync;
    for (sync = 0; sync < 3; sync++)
        crc = crc_byte(crc, 0xa1u);
    while (count--)
        crc = crc_byte(crc, mfm_byte(*field++));
    return crc;
}

#endif

#ifdef ALF_MFM_68000
/* These kernels have fixed-size, prevalidated inputs. Keep the bounded
 * controller protocol in C; the bounded scanner/ID CRC is in assembler. */
/* Position is a word offset; on success it advances to mark+1 for retry.
 * Narrow public sector arguments are widened before crossing the stack ABI. */
extern const uint16_t *alf_mfm_find_field(const uint16_t *words, uint32_t count,
                                         uint32_t sector, size_t *position);
extern uint32_t alf_mfm_decode_data(const uint16_t *field, uint8_t *payload);
extern void alf_mfm_encode_command(uint16_t *words, const uint8_t *payload);
#endif

static int read_sector(const uint16_t *words, size_t count, uint8_t sector,
                       uint8_t *payload, struct alf_da_status *status, size_t *cursor)
{
#ifdef ALF_MFM_68000
    size_t position = cursor ? *cursor : 0;
    const uint16_t *field;
    if (!words || !payload || position > count || count > UINT32_MAX / 2u)
        return -1;
    while ((field = alf_mfm_find_field(words, (uint32_t)count, (uint32_t)sector, &position))) {
        if (alf_mfm_decode_data(field, payload) == 0
            && (!status || alf_da_decode(payload, ALF_DA_SECTOR_SIZE, status) == 0)) {
            if (cursor) *cursor = position + ALF_DA_SECTOR_SIZE + 2;
            return 0;
        }
        /* A rejected data field cannot carry its preceding ID into a retry.
         * The next scanner invocation starts at mark+1 with no matching ID. */
    }
    return -1;
#else
    size_t i = cursor ? *cursor : 0, after_id = 0;
    if (!words || !payload || i > count)
        return -1;
    while (count - i >= 4) {
        uint8_t mark;
        if (words[i] != 0x4489u || words[i+1] != 0x4489u || words[i+2] != 0x4489u) {
            i++;
            continue;
        }
        i += 3;
        mark = mfm_byte(words[i]);
        if (mark == 0xfeu) {
            after_id = 0;
            if (count - i >= 7 && mfm_byte(words[i+1]) == 255u
                && mfm_byte(words[i+2]) == 0 && mfm_byte(words[i+3]) == sector
                && mfm_byte(words[i+4]) == 2 && field_crc(words + i, 7) == 0)
                after_id = i + 7;
        } else if (mark == 0xfbu && after_id && i >= after_id && i - after_id <= 64
                   && count - i >= 1 + ALF_DA_SECTOR_SIZE + 2) {
            if (field_crc(words + i, 1 + ALF_DA_SECTOR_SIZE + 2) == 0) {
                size_t j;
                for (j = 0; j < ALF_DA_SECTOR_SIZE; j++)
                    payload[j] = mfm_byte(words[i+1+j]);
                if (!status || alf_da_decode(payload, ALF_DA_SECTOR_SIZE, status) == 0) {
                    if (cursor) *cursor = i + 1 + ALF_DA_SECTOR_SIZE + 2;
                    return 0;
                }
            }
            after_id = 0;
        }
        i++;
    }
    return -1;
#endif
}

int alf_mfm_sector(const uint16_t *words, size_t count, uint8_t sector, uint8_t *payload)
{
    return read_sector(words, count, sector, payload, 0, 0);
}

/* A cursor belongs to one immutable capture. Fall back to the beginning for
 * out-of-order requests or a field cut by the capture boundary. No field is
 * stitched across the end; a complete later copy must exist in the buffer. */
int alf_mfm_sector_next(const uint16_t *words, size_t count, uint8_t sector,
                        uint8_t *payload, size_t *cursor)
{
    size_t start;
    if (!cursor || *cursor > count) return -1;
    start = *cursor;
    if (read_sector(words, count, sector, payload, 0, cursor) == 0) return 0;
    *cursor = 0;
    if (start) return read_sector(words, count, sector, payload, 0, cursor);
    return -1;
}

int alf_mfm_status(const uint16_t *words, size_t count, struct alf_da_status *out)
{
    uint8_t payload[ALF_DA_SECTOR_SIZE];
    if (!out)
        return -1;
    return read_sector(words, count, 0, payload, out, 0);
}

#ifndef ALF_MFM_68000
static uint16_t encode_mfm(uint8_t byte, unsigned int *previous)
{
    unsigned int mask;
    uint16_t word = 0;
    for (mask = 128; mask; mask >>= 1) {
        unsigned int data = (byte & mask) != 0;
        word = (word << 2) | ((!*previous && !data) << 1) | data;
        *previous = data;
    }
    return word;
}

#endif

int alf_mfm_command(uint16_t *words, size_t count, const uint8_t *payload)
{
#ifndef ALF_MFM_68000
    unsigned int i, previous = 1;
    uint16_t crc = 0xffffu;
#endif
    if (!words || count < ALF_MFM_COMMAND_WORDS || !payload)
        return -1;
#ifdef ALF_MFM_68000
    alf_mfm_encode_command(words, payload);
#else
    for (i = 0; i < 12; i++)
        *words++ = 0xaaaau;
    for (i = 0; i < 3; i++) {
        *words++ = 0x4489u;
        crc = crc_byte(crc, 0xa1u);
    }
    *words++ = encode_mfm(0x01u, &previous);
    *words++ = encode_mfm(0, &previous);
    crc = crc_byte(crc_byte(crc, 0x01u), 0);
    for (i = 0; i < ALF_DA_SECTOR_SIZE; i++) {
        *words++ = encode_mfm(payload[i], &previous);
        crc = crc_byte(crc, payload[i]);
    }
    *words++ = encode_mfm((uint8_t)(crc >> 8), &previous);
    *words++ = encode_mfm((uint8_t)crc, &previous);
    for (i = 0; i < 4; i++)
        *words++ = encode_mfm(0x4eu, &previous);
#endif
    return 0;
}
