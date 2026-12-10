/* Native C/68000 differential tests and CPU measurements. Synthetic track
 * and expected data are independently produced by Python/binascii. The input
 * DMA-sized buffer is allocated in Chip RAM, matching production contention.
 * This validates codecs, not a physical Gotek transaction.
 */
#include <exec/memory.h>
#include <proto/exec.h>
#include "alf_mfm.h"
#include "alf_profile.h"
#include "alf_mfm_fixture.inc"
int alf_reference_sector(const uint16_t *, size_t, uint8_t, uint8_t *);
int alf_reference_status(const uint16_t *, size_t, struct alf_da_status *);
int alf_reference_command(uint16_t *, size_t, const uint8_t *);
int alf_mfm_abi_check(void (*callback)(void), uint32_t, uint32_t, uint32_t, uint32_t);
void alf_smoke_break(void *, uint32_t);
/* Full-width integers exported to the debugger; no compiler-dependent packing. */
static struct {
    uint32_t magic, failure, checks, clock_checks;
    uint32_t reference_status, assembly_status, reference_window, assembly_window;
    uint32_t cursor_window, reference_encode, assembly_encode, animation;
} result;
static uint16_t *raw;
static uint8_t output[514], reference[514];
static uint16_t encoded[ALF_MFM_COMMAND_WORDS + 2], golden[ALF_MFM_COMMAND_WORDS];
#define CHECK(x) do { result.checks++; if (!(x)) { result.failure = __LINE__; goto done; } } while (0)
static int equal(const void *a, const void *b, unsigned int length)
{
    const uint8_t *left = a, *right = b;
    while (length--) if (*left++ != *right++) return 0;
    return 1;
}
static void rotate(unsigned int offset)
{
    for (unsigned int i = 0; i < 8192; i++) raw[i] = mfm_raw[(i + offset) % MFM_PERIOD];
}
void alf_mfm_smoke(void *bitmap, uint32_t (*clock)(void), unsigned int animation)
{
    uint32_t start;
    struct alf_da_status status, expected_status;
    size_t cursor;
    int a, b;
    result.magic = 0x4d464d31; /* MFM1 */
    result.failure = result.checks = result.clock_checks = 0;
    result.animation = animation;
    raw = AllocMem((8192 + 2) * sizeof(*raw), MEMF_CHIP);
    if (!raw) { result.failure = __LINE__; goto done; }
    result.checks++;
    *raw++ = 0x1234;
    raw[8192] = 0xabcd;
    rotate(0);
    if (animation) {
        /* Check fine-clock monotonicity over several beam/frame rollovers. */
        start = clock();
        uint32_t previous = start;
        while ((uint32_t)(previous - start) < 1000) {
            uint32_t now = clock();
            CHECK((uint32_t)(now - previous) < 312);
            previous = now;
            result.clock_checks++;
        }
        /* Rotational starts include split ID/data boundaries and repeated
         * complete later copies. Odd destination pointers are intentional. */
        static const unsigned int shifts[] = {0, 25, 30, 66, 517, 1100, 2401, 5190};
        for (unsigned int shift = 0; shift < sizeof(shifts)/sizeof(shifts[0]); shift++) {
            rotate(shifts[shift]);
            cursor = 0;
            for (unsigned int sector = 0; sector < 9; sector++) {
                output[0] = reference[0] = 0x5a;
                output[513] = reference[513] = 0xa5;
                a = alf_reference_sector(raw, 8192, sector, reference + 1);
                b = alf_mfm_sector_next(raw, 8192, sector, output + 1, &cursor);
                CHECK(a == 0 && b == 0);
                CHECK(equal(output + 1, reference + 1, 512));
                CHECK(equal(output + 1, mfm_expected + sector * 512, 512));
                CHECK(output[0] == 0x5a && output[513] == 0xa5);
            }
        }
        rotate(0);
        /* Truncated data, missing ID, corrupt CRC then a later valid copy. */
        for (unsigned int sector = 0; sector < 9; sector++) {
            unsigned int end = mfm_ends[sector];
            a = alf_reference_sector(raw, end - 1, sector, reference + 1);
            b = alf_mfm_sector(raw, end - 1, sector, output + 1);
            CHECK(a == -1 && b == -1);
            raw[end - 1] ^= 1;
            a = alf_reference_sector(raw, 8192, sector, reference + 1);
            b = alf_mfm_sector(raw, 8192, sector, output + 1);
            CHECK(a == b);
            if (!a) CHECK(equal(output + 1, reference + 1, 512));
            CHECK(alf_mfm_sector(raw, end, sector, output + 1) == -1);
            raw[end - 1] ^= 1;
        }
        CHECK(alf_mfm_sector(raw + 34, mfm_ends[0] - 34, 0, output + 1) == -1);
        cursor = 8193;
        CHECK(alf_mfm_sector_next(raw, 8192, 1, output + 1, &cursor) == -1);
        CHECK(alf_mfm_sector(0, 0, 0, output + 1) == -1);
        CHECK(alf_mfm_status(raw, 8192, 0) == -1);
        CHECK(alf_mfm_command(encoded + 1, ALF_MFM_COMMAND_WORDS - 1, output + 1) == -1);
        CHECK(alf_mfm_command(0, ALF_MFM_COMMAND_WORDS, output + 1) == -1);
        CHECK(alf_mfm_command(encoded + 1, ALF_MFM_COMMAND_WORDS, 0) == -1);
        /* Deterministic random bytes cover every possible byte and preceding
         * data-bit state; compare every command word, including final gaps. */
        uint32_t random = 0x12345678;
        for (unsigned int packet = 0; packet < 16; packet++) {
            for (unsigned int i = 0; i < 512; i++) {
                random = random * 1664525u + 1013904223u;
                output[i + 1] = (uint8_t)(random >> 24);
            }
            encoded[0] = 0x2468;
            encoded[ALF_MFM_COMMAND_WORDS + 1] = 0x1357;
            CHECK(alf_reference_command(golden, ALF_MFM_COMMAND_WORDS, output + 1) == 0);
            CHECK(alf_mfm_command(encoded + 1, ALF_MFM_COMMAND_WORDS, output + 1) == 0);
            CHECK(equal(golden, encoded + 1, sizeof(golden)));
            CHECK(encoded[0] == 0x2468 && encoded[ALF_MFM_COMMAND_WORDS + 1] == 0x1357);
        }
        CHECK(alf_mfm_abi_check((void (*)(void))alf_mfm_sector, (uint32_t)raw, 8192, 1, (uint32_t)(output + 1)) == 0);
        CHECK(alf_mfm_abi_check((void (*)(void))alf_mfm_sector, (uint32_t)raw, 3, 1, (uint32_t)(output + 1)) == 0);
        CHECK(alf_mfm_abi_check((void (*)(void))alf_mfm_command, (uint32_t)(encoded + 1), ALF_MFM_COMMAND_WORDS, (uint32_t)(output + 1), 0) == 0);
        CHECK(alf_mfm_abi_check((void (*)(void))alf_mfm_command, 0, 0, 0, 0) == 0);
        CHECK(alf_mfm_abi_check((void (*)(void))alf_mfm_status, (uint32_t)raw, 8192, (uint32_t)&status, 0) == 0);
    }
    rotate(0);
    start = clock();
    a = alf_reference_status(raw, 8192, &expected_status);
    result.reference_status = clock() - start;
    start = clock();
    b = alf_mfm_status(raw, 8192, &status);
    result.assembly_status = clock() - start;
    CHECK(a == 0 && b == 0 && status.selected_slot == 0x1234 && status.data_sectors == 8);
    CHECK(equal(status.firmware, expected_status.firmware, sizeof(status.firmware)));
    start = clock();
    for (unsigned int i = 1; i <= 8; i++) alf_reference_sector(raw, 8192, i, output + 1);
    result.reference_window = clock() - start;
    start = clock();
    for (unsigned int i = 1; i <= 8; i++) alf_mfm_sector(raw, 8192, i, output + 1);
    result.assembly_window = clock() - start;
    cursor = 0;
    start = clock();
    for (unsigned int i = 1; i <= 8; i++) alf_mfm_sector_next(raw, 8192, i, output + 1, &cursor);
    result.cursor_window = clock() - start;
    start = clock();
    for (unsigned int repeat = 0; repeat < 8; repeat++)
        alf_reference_command(golden, ALF_MFM_COMMAND_WORDS, output + 1);
    result.reference_encode = (clock() - start) / 8;
    start = clock();
    for (unsigned int repeat = 0; repeat < 8; repeat++)
        alf_mfm_command(encoded + 1, ALF_MFM_COMMAND_WORDS, output + 1);
    result.assembly_encode = (clock() - start) / 8;
    CHECK(equal(golden, encoded + 1, sizeof(golden)));
    CHECK(raw[-1] == 0x1234 && raw[8192] == 0xabcd);
done:
    if (raw) FreeMem(raw - 1, (8192 + 2) * sizeof(*raw));
    alf_smoke_break(bitmap, (uint32_t)&result);
}
