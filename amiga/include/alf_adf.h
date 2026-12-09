#ifndef ALF_ADF_H
#define ALF_ADF_H

#include <stdint.h>

#define ALF_ADF_CYLINDER_BYTES (22u * 512u)
uint32_t alf_adf_cylinder_crc(const uint8_t *data);

#endif
