/* A.L.F. transport-independent Direct Access payload codec. */
#ifndef ALF_DA_H
#define ALF_DA_H
#include <stddef.h>
#include <stdint.h>
#define ALF_DA_SECTOR_SIZE 512u
#define ALF_DA_SELECT_SLOT 4u
#define ALF_DA_SET_LBA 1u
struct alf_da_status {
    char firmware[13];
    uint32_t lba;
    uint16_t selected_slot;
    uint8_t command_count, read_count, write_count, command_status, data_sectors;
};
/* Return 0 on success, -1 on invalid length/signature/argument.
 * Payload only: the transport must provide MFM framing, CRC and timeouts.
 * selected_slot describes the DA logical selection, not mount completion. */
int alf_da_encode(uint8_t *sector, size_t length, uint8_t command, uint32_t value);
int alf_da_encode_name(uint8_t *sector, size_t length, const char *name);
int alf_da_decode(const uint8_t *sector, size_t length, struct alf_da_status *out);
#endif
