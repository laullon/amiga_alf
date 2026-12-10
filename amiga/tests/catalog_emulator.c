/* Native same-input comparison. Reuse the production record allocation:
 * one array is cleared between runs, avoiding a second 300 KiB allocation.
 * CRCs include identically zeroed tails/padding and all populated records.
 * Allocation, clearing, comparison CRCs and debugger output are not timed.
 */
#include "alf_catalog.h"
#include "alf_adf.h"
void alf_reference_catalog_begin(struct alf_catalog_parser *, struct alf_catalog_game *, size_t);
int alf_reference_catalog_feed(void *, const uint8_t *, size_t);
int alf_reference_catalog_finish(struct alf_catalog_parser *);
int alf_reference_catalog_parse(const char *, size_t, struct alf_catalog_game *, size_t);
int alf_catalog_field_68000(const char **, const char *, char *, uint32_t);
int alf_catalog_decimal_68000(const char **, const char *, uint32_t, unsigned int *);
int alf_catalog_crc_68000(const char *, uint32_t *);
const uint8_t *alf_catalog_find_lf_68000(const uint8_t *, uint32_t);
int alf_mfm_abi_check(void (*)(void), uint32_t, uint32_t, uint32_t, uint32_t);
void alf_smoke_break(void *, uint32_t);
static struct { uint32_t magic, failure, records, before, after, before_crc, after_crc; } result;
static void clear_records(struct alf_catalog_parser *parser)
{
    uint8_t *bytes = (uint8_t *)parser->games;
    size_t size = parser->capacity * sizeof(*parser->games);
    while (size--) *bytes++ = 0;
}
/* Exercise invalid input through the actual assembly helpers, not only the
 * portable C fallback. One-record outputs keep the 1 MiB peak unchanged. */
static int malformed_and_abi(void)
{
    static const char sample[] = "ALF3\nGame|GAME|DISK1.ADF|0001|1234ABcd|0022|ffffffff|ACTION|1991|1\n";
    struct guarded { uint8_t before[2]; struct alf_catalog_game game; uint8_t after[2]; } old, fast;
    char input[sizeof(sample)], text[32];
    const char *cursor;
    unsigned int value;
    uint32_t random = 0x13572468;
    for (unsigned int trial = 0; trial < 256; trial++) {
        uint8_t *a = (uint8_t *)&old, *b = (uint8_t *)&fast;
        for (unsigned int i = 0; i < sizeof(old); i++) a[i] = b[i] = 0;
        for (unsigned int i = 0; i < sizeof(sample); i++) input[i] = sample[i];
        old.before[0] = fast.before[0] = 0xa5;
        old.after[0] = fast.after[0] = 0x5a;
        random = random * 1664525u + 1013904223u;
        input[(random >> 8) % (sizeof(sample) - 1)] = (char)trial;
        size_t length = trial & 1 ? sizeof(sample) - 1 : random % sizeof(sample);
        int x = alf_reference_catalog_parse(input, length, &old.game, 1);
        int y = alf_catalog_parse(input, length, &fast.game, 1);
        if (x != y) return __LINE__;
        if (x > 0) {
            a = (uint8_t *)&old.game; b = (uint8_t *)&fast.game;
            for (unsigned int i = 0; i < sizeof(old.game); i++) if (a[i] != b[i]) return __LINE__;
        }
        if (old.before[0] != 0xa5 || fast.before[0] != 0xa5
            || old.after[0] != 0x5a || fast.after[0] != 0x5a) return __LINE__;
    }
    static const char field[] = "ABC|";
    cursor = field;
    if (alf_mfm_abi_check((void (*)(void))alf_catalog_field_68000, (uint32_t)&cursor,
        (uint32_t)(field + 4), (uint32_t)text, (3u << 16) | (2u << 8) | '|')) return __LINE__;
    cursor = field;
    if (alf_mfm_abi_check((void (*)(void))alf_catalog_field_68000, (uint32_t)&cursor,
        (uint32_t)(field + 4), (uint32_t)text, (1u << 16) | (2u << 8) | '|')) return __LINE__;
    static const char number[] = "1759|";
    cursor = number;
    if (alf_mfm_abi_check((void (*)(void))alf_catalog_decimal_68000, (uint32_t)&cursor,
        (uint32_t)(number + 5), 1759, (uint32_t)&value)) return __LINE__;
    cursor = number;
    if (alf_mfm_abi_check((void (*)(void))alf_catalog_decimal_68000, (uint32_t)&cursor,
        (uint32_t)(number + 4), 1759, (uint32_t)&value)) return __LINE__;
    static const char checksum[] = "FFFFFFFF|", invalid[] = "FFFFFFFX|";
    if (alf_mfm_abi_check((void (*)(void))alf_catalog_crc_68000, (uint32_t)checksum,
        (uint32_t)&value, 0, 0)) return __LINE__;
    if (alf_mfm_abi_check((void (*)(void))alf_catalog_crc_68000, (uint32_t)invalid,
        (uint32_t)&value, 0, 0)) return __LINE__;
    static const char newline[] = "A\nB";
    if (alf_catalog_find_lf_68000((const uint8_t *)newline, 3) != (const uint8_t *)newline + 1
        || alf_catalog_find_lf_68000((const uint8_t *)newline, 1) != (const uint8_t *)newline + 1
        || alf_catalog_find_lf_68000((const uint8_t *)newline, 0) != (const uint8_t *)newline) return __LINE__;
    if (alf_mfm_abi_check((void (*)(void))alf_catalog_find_lf_68000, (uint32_t)newline, 3, 0, 0)
        || alf_mfm_abi_check((void (*)(void))alf_catalog_find_lf_68000, (uint32_t)newline, 0, 0, 0)) return __LINE__;
    return 0;
}
int alf_catalog_smoke(struct alf_catalog_parser *parser, const uint8_t *bytes, size_t length,
                       uint32_t (*clock)(void), void *bitmap)
{
    struct alf_catalog_parser old;
    int count;
    uint32_t start;
    result.magic = 0x43415431; /* CAT1 */
    result.failure = malformed_and_abi();
    if (result.failure) goto done;
    clear_records(parser);
    start = clock();
    alf_reference_catalog_begin(&old, parser->games, parser->capacity);
    for (size_t at = 0; at < length; at += 512) {
        size_t take = length - at < 512 ? length - at : 512;
        if (alf_reference_catalog_feed(&old, bytes + at, take)) { result.failure = __LINE__; goto done; }
    }
    count = alf_reference_catalog_finish(&old);
    result.before = clock() - start;
    if (count < 1) { result.failure = __LINE__; goto done; }
    result.records = count;
    result.before_crc = alf_adf_crc((const uint8_t *)parser->games, count * sizeof(*parser->games));
    clear_records(parser);
    start = clock();
    alf_catalog_begin(parser, parser->games, parser->capacity);
    for (size_t at = 0; at < length; at += 512) {
        size_t take = length - at < 512 ? length - at : 512;
        if (alf_catalog_feed(parser, bytes + at, take)) { result.failure = __LINE__; goto done; }
    }
    count = alf_catalog_finish(parser);
    result.after = clock() - start;
    if (count != (int)result.records) { result.failure = __LINE__; goto done; }
    result.after_crc = alf_adf_crc((const uint8_t *)parser->games, count * sizeof(*parser->games));
    if (result.before_crc != result.after_crc) result.failure = __LINE__;
done:
    alf_smoke_break(bitmap, (uint32_t)&result);
    return result.failure ? -1 : 0;
}
