/* Portable C checks for prepared cache records. Their caller still validates
 * container identity/version/lengths and checks integrity before publication.
 * Only this CPU-bound unit uses O2; disk, IRQ and wait code keeps global Os.
 */
#include "alf_cache_checks.h"

#if defined(__m68k__) && defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize ("O2")
#endif

/* Reuse the unchanged byte table also used by disk verification and the LZ4
 * assembly backend. The three generated tables add advances by 1/2/3 bytes. */
extern const uint32_t alf_crc32_table[256];
#include "alf_cache_crc_tables.inc"

uint32_t alf_cache_crc32(const uint8_t *bytes, size_t length)
{
    uint32_t crc = UINT32_MAX;
    while (length >= 4) {
        /* Four byte-wise CRC updates expand into four table contributions.
         * Split the accumulator into 16-bit halves: a plain 68000 can extract
         * the upper half with SWAP, avoiding repeated long eight-bit shifts.
         * Explicit byte loads are safe for odd pointers and strict aliasing;
         * no host-endian casts, wild word reads or padded input are required. */
        uint16_t low = (uint16_t)crc, high = (uint16_t)(crc >> 16);
        crc = crc_after_3[(low ^ bytes[0]) & 255u]
            ^ crc_after_2[((low >> 8) ^ bytes[1]) & 255u]
            ^ crc_after_1[(high ^ bytes[2]) & 255u]
            ^ alf_crc32_table[((high >> 8) ^ bytes[3]) & 255u];
        bytes += 4;
        length -= 4;
    }
    /* Preserve all 0..3-byte tails, including zero-length/NULL input. */
    while (length--) crc = (crc >> 8) ^ alf_crc32_table[(crc ^ *bytes++) & 255u];
    return crc ^ UINT32_MAX;
}

static inline int field_ok(const char *text, uint16_t remaining, int empty)
{
    const uint8_t *cursor = (const uint8_t *)text;
    if (!remaining || (!empty && !*cursor)) return 0;
    do {
        uint8_t byte = *cursor++;
        --remaining;
        if (!byte) {
            /* Check every tail byte, including nonzero data after a NUL.
             * Count down instead of recomputing end-pointer differences.
             * Byte groups are safe for odd pointers and short fields. */
            while (remaining >= 4) {
                if (cursor[0] | cursor[1] | cursor[2] | cursor[3]) return 0;
                cursor += 4;
                remaining -= 4;
            }
            while (remaining--) if (*cursor++) return 0;
            return 1;
        }
        /* Narrow the subtraction back to one unsigned byte. A 68000 can use
         * byte arithmetic; values below space wrap and fail the same range. */
        if ((uint8_t)(byte - 32u) > 94u) return 0;
    } while (remaining);
    return 0; /* A full field without a NUL is invalid. */
}

size_t alf_cache_valid_prefix(const struct alf_catalog_game *games, size_t count)
{
    const struct alf_catalog_game *game = games;
    size_t accepted = 0;
    while (accepted != count) {
        if (!field_ok(game->title, sizeof(game->title), 0)
            || !field_ok(game->folder, sizeof(game->folder), 1)
            || !field_ok(game->image, sizeof(game->image), 0)
            || !field_ok(game->genre, sizeof(game->genre), 0)
            || !field_ok(game->year, sizeof(game->year), 0)
            || !game->disks || game->disks > 99 || game->sample_sector < 22
            || game->sample_sector >= 1760 || game->category > 2 || game->favourite > 1)
            break;
        ++game;
        ++accepted;
    }
    return accepted;
}

#if defined(__m68k__) && defined(__GNUC__)
#pragma GCC pop_options
#endif
