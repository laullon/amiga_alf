/* Test-only portable oracle: never linked into the official launcher. */
#undef ALF_MFM_68000
#define alf_mfm_sector alf_reference_sector
#define alf_mfm_sector_next alf_reference_sector_next
#define alf_mfm_status alf_reference_status
#define alf_mfm_command alf_reference_command
#include "../src/alf_mfm.c"
