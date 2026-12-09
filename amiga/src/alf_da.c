#include "alf_da.h"
enum { SELECT_NAME = 10, MAX_IMAGE_NAME = 255 };
static const uint8_t signature[8] = {'H','x','C','F','E','D','A',0};

int alf_da_encode(uint8_t *sector, size_t length, uint8_t command, uint32_t value)
{
    size_t i;
    unsigned int bytes;
    if (!sector || length != ALF_DA_SECTOR_SIZE)
        return -1;
    if (command == ALF_DA_SELECT_SLOT && value <= 65535u)
        bytes = 2;
    else if (command == ALF_DA_SET_LBA)
        bytes = 4;
    else
        return -1;
    for (i = 0; i < length; i++)
        sector[i] = 0;
    for (i = 0; i < sizeof(signature); i++)
        sector[i] = signature[i];
    sector[8] = command;
    for (i = 0; i < bytes; i++)
        sector[9+i] = (uint8_t)(value >> (8*i));
    if (command == ALF_DA_SET_LBA)
        sector[13] = 0xa5; /* matches the reference selector */
    return 0;
}

int alf_da_encode_name(uint8_t *sector, size_t length, const char *name)
{
    size_t i, name_length = 0;
    if (!sector || length != ALF_DA_SECTOR_SIZE || !name)
        return -1;
    while (name_length <= MAX_IMAGE_NAME && name[name_length])
        name_length++;
    if (!name_length || name_length > MAX_IMAGE_NAME)
        return -1;
    for (i = 0; i < sizeof(signature); i++)
        sector[i] = signature[i];
    sector[8] = SELECT_NAME;
    for (i = 0; i < name_length; i++)
        sector[9+i] = (uint8_t)name[i];
    for (i = 9 + name_length; i < length; i++)
        sector[i] = 0;
    return 0;
}

int alf_da_decode(const uint8_t *sector, size_t length, struct alf_da_status *out)
{
    size_t i;
    uint32_t lba = 0;
    if (!sector || !out || length != ALF_DA_SECTOR_SIZE)
        return -1;
    for (i = 0; i < sizeof(signature); i++)
        if (sector[i] != signature[i])
            return -1;
    /* Byte access avoids unaligned loads and works on big-endian 68000. */
    for (i = 0; i < 4; i++)
        lba |= (uint32_t)sector[20+i] << (8*i);
    out->lba = lba;
    for (i = 0; i < 12; i++)
        out->firmware[i] = (char)sector[8+i];
    out->firmware[12] = 0;
    out->command_count = sector[24];
    out->read_count = sector[25];
    out->write_count = sector[26];
    out->command_status = sector[27];
    out->data_sectors = sector[33];
    out->selected_slot = (uint16_t)((uint16_t)sector[34] | ((uint16_t)sector[35] << 8));
    return 0;
}
