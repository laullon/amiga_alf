#include "alf_adf.h"

/* Reflected IEEE CRC-32, matching Python zlib.crc32 in the catalog builder.
 * Used as a disk fingerprint, not as authentication. */
uint32_t alf_adf_crc(const uint8_t *data, size_t length)
{
    uint32_t crc = UINT32_MAX;
    size_t offset;
    unsigned int bit;
    for (offset = 0; offset < length; offset++) {
        crc ^= data[offset];
        for (bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ ((crc & 1u) ? UINT32_C(0xedb88320) : 0);
    }
    return crc ^ UINT32_MAX;
}
