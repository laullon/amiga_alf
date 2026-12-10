/* Portable independent-path oracle, never linked into the hardware ADF. */
#undef ALF_LZ4_68000
#define alf_lz4_decode alf_lz4_reference_decode
#include "../src/alf_lz4.c"
