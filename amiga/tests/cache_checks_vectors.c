/* Independent old validator and bitwise CRC for host/native differential
 * checks. This file is linked only into emulator smoke or host test binaries.
 * It runs after the startup timer, never in the measured loading routine. */
#include "alf_cache_checks.h"

static uint32_t reference_crc(const uint8_t *p, size_t length)
{
    uint32_t crc = UINT32_MAX;
    while (length--) {
        crc ^= *p++;
        for (unsigned int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ ((crc & 1u) ? UINT32_C(0xedb88320) : 0);
    }
    return crc ^ UINT32_MAX;
}
/* Frozen from c011e15. Deliberately retain indexing and both ASCII tests. */
static int reference_field(const char *text, unsigned int size, int empty)
{
    unsigned int at = 0;
    while (at < size && text[at]) {
        if ((unsigned char)text[at] < 32 || (unsigned char)text[at] > 126) return 0;
        at++;
    }
    if (at == size || (!at && !empty)) return 0;
    while (at < size) if (text[at++]) return 0;
    return 1;
}
static size_t reference_prefix(const struct alf_catalog_game *games, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        const struct alf_catalog_game *g = &games[i];
        if (!reference_field(g->title, sizeof(g->title), 0)
            || !reference_field(g->folder, sizeof(g->folder), 1)
            || !reference_field(g->image, sizeof(g->image), 0)
            || !reference_field(g->genre, sizeof(g->genre), 0)
            || !reference_field(g->year, sizeof(g->year), 0)
            || !g->disks || g->disks > 99 || g->sample_sector < 22
            || g->sample_sector >= 1760 || g->category > 2 || g->favourite > 1) return i;
    }
    return count;
}
static void copy_text(char *to, const char *from)
{
    do { *to++ = *from; } while (*from++);
}
static void valid_game(struct alf_catalog_game *g)
{
    uint8_t *bytes = (uint8_t *)g;
    for (size_t i = 0; i < sizeof(*g); i++) bytes[i] = 0;
    copy_text(g->title, "Prepared game"); copy_text(g->folder, "GAME0001");
    copy_text(g->image, "D01.ADF"); copy_text(g->genre, "ACTION");
    copy_text(g->year, "1991");
    g->crc = UINT32_C(0x12345678); g->sample_crc = UINT32_C(0xabcdef01);
    g->sample_sector = 22; g->disks = 2; g->category = 1; g->favourite = 0;
}
int alf_cache_check_vectors(int exhaustive, uint32_t *checks)
{
    uint8_t input[133];
    struct alf_catalog_game records[3];
    *checks = 0;
    if (alf_cache_crc32(0, 0) || alf_cache_valid_prefix(0, 0)
        || alf_cache_crc32((const uint8_t *)"123456789", 9) != UINT32_C(0xcbf43926))
        return __LINE__;
    ++*checks;
    for (unsigned int i = 0; i < sizeof(input); i++) input[i] = (uint8_t)(i * 73 + (i >> 3));
    for (unsigned int alignment = 0; alignment < 4; alignment++) {
        for (unsigned int length = 0; length <= 129; length++) {
            if (alf_cache_crc32(input + alignment, length) != reference_crc(input + alignment, length))
                return __LINE__;
            ++*checks;
        }
    }
    for (unsigned int i = 0; i < 3; i++) valid_game(&records[i]);
    for (unsigned int count = 0; count <= 3; count++) {
        if (alf_cache_valid_prefix(records, count) != count) return __LINE__;
        ++*checks;
    }
    uint8_t *mutated = (uint8_t *)&records[1];
    static const uint8_t edges[] = {0, 1, 31, 32, 126, 127, 128, 255};
    for (size_t offset = 0; offset < sizeof(records[1]); offset++) {
        uint8_t saved = mutated[offset];
        for (unsigned int value = 0; value < (exhaustive ? 256u : sizeof(edges)); value++) {
            mutated[offset] = exhaustive ? (uint8_t)value : edges[value];
            if (alf_cache_valid_prefix(records, 3) != reference_prefix(records, 3)) return __LINE__;
            ++*checks;
        }
        mutated[offset] = saved;
    }
    /* Explicit prefix failures at each position, empty optional folder,
     * maximal valid title, a missing NUL and nonzero data after a NUL. */
    for (unsigned int i = 0; i < 3; i++) {
        records[i].disks = 0;
        if (alf_cache_valid_prefix(records, 3) != i) return __LINE__;
        records[i].disks = 2;
        ++*checks;
    }
    for (unsigned int i = 0; i < sizeof(records[0].folder); i++) records[0].folder[i] = 0;
    for (unsigned int i = 0; i < sizeof(records[0].title)-1; i++) records[0].title[i] = '~';
    if (alf_cache_valid_prefix(records, 3) != 3) return __LINE__;
    ++*checks;
    records[0].title[sizeof(records[0].title)-1] = 'X';
    if (alf_cache_valid_prefix(records, 3)) return __LINE__;
    ++*checks;
    valid_game(&records[0]); records[0].image[12] = 'X';
    if (alf_cache_valid_prefix(records, 3)) return __LINE__;
    ++*checks;
    return 0;
}

#ifdef ALF_CACHE_CHECKS_TEST_MAIN
#include <stdio.h>
#include <stdlib.h>
int main(void)
{
    uint32_t checks;
    int failure = alf_cache_check_vectors(1, &checks);
    if (failure) { fprintf(stderr, "cache check failure at line %d\n", failure); return 1; }
    /* Exact-size allocations put the logical end at ASan's red zone. All
     * four pointer alignments and each short 0..3-byte tail are covered. */
    for (unsigned int alignment = 0; alignment < 4; alignment++) {
        for (size_t length = 1; length <= 129; length++) {
            uint8_t *storage = malloc(length + alignment);
            if (!storage) return 1;
            uint8_t *bytes = storage + alignment;
            for (size_t i = 0; i < length; i++) bytes[i] = (uint8_t)(i * 73);
            uint32_t expected = reference_crc(bytes, length);
            uint32_t observed = alf_cache_crc32(bytes, length);
            free(storage);
            if (expected != observed) return 1;
        }
    }
    printf("Verified %lu differential cache checks and 516 exact-span CRC allocations\n", (unsigned long)checks);
    return 0;
}
#endif
