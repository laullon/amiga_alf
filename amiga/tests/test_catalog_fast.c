/* Compare optimized ALF3 semantics to the frozen parser, including arbitrary
 * byte mutations and sector/chunk boundaries. Padding is initialized equally;
 * output contents are compared only after a successful complete parse. */
#include "alf_catalog.h"
#include <assert.h>
#include <string.h>
void alf_reference_catalog_begin(struct alf_catalog_parser *, struct alf_catalog_game *, size_t);
int alf_reference_catalog_feed(void *, const uint8_t *, size_t);
int alf_reference_catalog_finish(struct alf_catalog_parser *);
static void compare(const uint8_t *input, size_t length, size_t chunk, size_t capacity)
{
    struct guarded { uint8_t before[16]; struct alf_catalog_game games[3]; uint8_t after[16]; } a, b;
    struct alf_catalog_parser old, fast;
    memset(&a, 0, sizeof(a)); memset(&b, 0, sizeof(b));
    memset(a.before, 0xa5, 16); memset(a.after, 0x5a, 16);
    memset(b.before, 0xa5, 16); memset(b.after, 0x5a, 16);
    alf_reference_catalog_begin(&old, a.games, capacity);
    alf_catalog_begin(&fast, b.games, capacity);
    for (size_t position = 0; position < length;) {
        size_t take = length - position < chunk ? length - position : chunk;
        int x = alf_reference_catalog_feed(&old, input + position, take);
        int y = alf_catalog_feed(&fast, input + position, take);
        assert(x == y);
        position += take;
        if (x) break;
    }
    int x = alf_reference_catalog_finish(&old), y = alf_catalog_finish(&fast);
    assert(x == y);
    if (x > 0) assert(!memcmp(a.games, b.games, (size_t)x * sizeof(a.games[0])));
    for (unsigned int i = 0; i < 16; i++) {
        assert(a.before[i] == 0xa5 && b.before[i] == 0xa5);
        assert(a.after[i] == 0x5a && b.after[i] == 0x5a);
    }
    if (fast.failed) {
        assert(alf_catalog_feed(&fast, (const uint8_t *)"ALF3\n", 5) == -1);
        assert(alf_catalog_finish(&fast) == -1);
    }
}
int main(void)
{
    static const char *const samples[] = {
        "ALF3\r\nAnother World|AWORLD|DISK1.ADF|2|4c3fbb82|22|abcdef01|ADVENTURE|1991|0\r\n",
        "ALF3\nR-Type||RTYPE.ADF|0001|3AAE9EBE|00022|abCDef01|ACTION||1",
        "ALF3\nGame|GAME_1|G1.ADF|99|00000000|1759|ffffffff|RACING|0000|0\n\n\r\n",
        "ALF3", "ALF3\n", "ALF3\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01|UNKNOWN||0|extra\n"
    };
    uint8_t mutation[256];
    uint32_t random = 0x8bcaf123;
    for (unsigned int sample = 0; sample < sizeof(samples)/sizeof(samples[0]); sample++) {
        size_t length = strlen(samples[sample]);
        for (size_t split = 1; split <= length + 1; split++)
            for (size_t capacity = 0; capacity <= 3; capacity++)
                compare((const uint8_t *)samples[sample], length, split, capacity);
        for (unsigned int iteration = 0; iteration < 4096; iteration++) {
            memcpy(mutation, samples[sample], length);
            random = random * 1664525u + 1013904223u;
            mutation[(random >> 8) % length] = (uint8_t)(iteration & 255);
            if (iteration & 1) mutation[(random >> 16) % length] = (uint8_t)(random >> 24);
            compare(mutation, iteration & 2 ? (random % (length + 1)) : length,
                    1 + (random % 67), 3);
        }
    }
    memset(mutation, 'X', sizeof(mutation));
    for (size_t length = 127; length <= 130; length++) {
        mutation[length] = '\n';
        compare(mutation, length + 1, 1, 3);
        compare(mutation, length + 1, 512, 3);
        mutation[length] = 'X';
    }
    compare((const uint8_t *)"", 0, 512, 0);
    return 0;
}
