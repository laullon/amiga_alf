#include "alf_adf.h"

uint32_t alf_adf_cylinder_crc(const uint8_t *data)
{
    uint32_t crc = UINT32_MAX;
    unsigned int offset, bit;
    for (offset = 0; offset < ALF_ADF_CYLINDER_BYTES; offset++) {
        crc ^= data[offset];
        for (bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ ((crc & 1u) ? UINT32_C(0xedb88320) : 0);
    }
    return crc ^ UINT32_MAX;
}
