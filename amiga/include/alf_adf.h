#ifndef ALF_ADF_H
#define ALF_ADF_H

#include <stddef.h>
#include <stdint.h>

#define ALF_ADF_SECTOR_BYTES 512u
#define ALF_ADF_CYLINDER_SECTORS 22u
#define ALF_ADF_SECTORS 1760u
#define ALF_ADF_CYLINDER_BYTES (ALF_ADF_CYLINDER_SECTORS * ALF_ADF_SECTOR_BYTES)

uint32_t alf_adf_crc(const uint8_t *data, size_t length);

#endif
