#ifndef ALF_MFM_H
#define ALF_MFM_H

#include "alf_da.h"

/* Extract the status sector from word-aligned, raw DD MFM. Validate the
 * cylinder/head/sector/size and both IBM CRCs before decoding the payload. */
int alf_mfm_sector(const uint16_t *words, size_t count, uint8_t sector, uint8_t *payload);
/* Optional advancing cursor. Set to zero after EVERY capture or command
 * write; offsets are invalid after any buffer replacement. On failure ignore
 * payload bytes; a corrupt field may have been decoded before CRC rejection.
 * Raw words must be even-aligned; payload bytes may be odd-aligned. */
int alf_mfm_sector_next(const uint16_t *words, size_t count, uint8_t sector,
                        uint8_t *payload, size_t *cursor);
int alf_mfm_status(const uint16_t *words, size_t count, struct alf_da_status *out);

/* IBM MFM command field with the FlashFloppy named-sector mark, sector 0. */
#define ALF_MFM_COMMAND_WORDS (12u + 3u + 2u + ALF_DA_SECTOR_SIZE + 2u + 4u)
int alf_mfm_command(uint16_t *words, size_t count, const uint8_t *payload);

#endif
