#ifndef ALF_MFM_H
#define ALF_MFM_H

#include "alf_da.h"

/* Extract the status sector from word-aligned, raw DD MFM. Validate the
 * cylinder/head/sector/size and both IBM CRCs before decoding the payload. */
int alf_mfm_status(const uint16_t *words, size_t count, struct alf_da_status *out);

#endif
