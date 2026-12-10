#ifndef ALF_PACKED_H
#define ALF_PACKED_H
#include "alf_catalog.h"
#define ALF_PACK_BLOCK 16384u
#define ALF_PACK_INPUT (ALF_PACK_BLOCK + ALF_PACK_BLOCK / 255u + 16u)
#define ALF_PACK_FILE_BYTES (12ul + 32ul * (8ul + ALF_PACK_INPUT))
/* ALZ1: 12-byte BE header (magic/raw bytes/block size/block count), then
 * 8-byte BE block headers (raw length/packed length/CRC32) and raw LZ4.
 * One fixed allocation, no full-catalog text or history allocation. */
struct alf_packed_stream {
    struct alf_catalog_parser *parser;
    uint32_t total, produced, blocks, decoded, crc;
    unsigned int state, used, raw, packed, failed;
    uint8_t header[12], input[ALF_PACK_INPUT], output[ALF_PACK_BLOCK];
};
void alf_packed_begin(struct alf_packed_stream *, struct alf_catalog_parser *);
int alf_packed_feed(void *, const uint8_t *, size_t);
int alf_packed_finish(const struct alf_packed_stream *);
/* Separate input/output buffers. Bounds checked; output undefined on error.
 * Empty raw LZ4 is accepted by the codec, but container blocks are nonempty. */
int alf_lz4_decode(const uint8_t *, uint32_t, uint8_t *, uint32_t);
#endif
