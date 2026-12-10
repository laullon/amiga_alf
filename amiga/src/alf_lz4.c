#include "alf_packed.h"
#ifdef ALF_LZ4_68000
extern int alf_lz4_decode_68000(const uint8_t *, uint32_t, uint8_t *, uint32_t);
#endif
int alf_lz4_decode(const uint8_t *input, uint32_t size, uint8_t *output, uint32_t limit)
{
    if (!input || !output || !size || size > ALF_PACK_INPUT || limit > ALF_PACK_BLOCK) return -1;
#ifdef ALF_LZ4_68000
    return alf_lz4_decode_68000(input, size, output, limit);
#else
    uint32_t r = 0, w = 0;
    while (r < size) {
        uint32_t token = input[r++], count = token >> 4, extra;
        if (count == 15) {
            do {
                if (r == size) return -1;
                extra = input[r++]; count += extra;
                if (count > limit) return -1;
            } while (extra == 255);
        }
        if (count > size-r || count > limit-w) return -1;
        while (count--) output[w++] = input[r++];
        if (r == size) return w == limit ? 0 : -1;
        if (size-r < 2) return -1;
        uint32_t offset = input[r] | ((uint32_t)input[r+1] << 8); r += 2;
        if (!offset || offset > w) return -1;
        count = token & 15;
        if (count == 15) {
            do {
                if (r == size) return -1;
                extra = input[r++]; count += extra;
                if (count > limit) return -1;
            } while (extra == 255);
        }
        count += 4;
        if (count > limit-w) return -1;
        while (count--) { output[w] = output[w-offset]; w++; }
    }
    return -1;
#endif
}
