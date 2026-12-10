#ifndef ALF_CATALOG_H
#define ALF_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#define ALF_CATALOG_BYTES 8192

/* Parsed ASCII record. crc covers cylinder zero; sample_crc covers the
 * 512-byte sector at the zero-based sample_sector. ALF1 sets the sample to
 * zero for legacy parsing; the runtime launcher requires an ALF2/ALF3 sample.
 * ALF3 adds genre, year and initial favourite;
 * ALF2 uses placeholder metadata. */
struct alf_catalog_game {
    char title[24], folder[9], image[13];
    uint32_t crc, sample_crc;
    uint16_t sample_sector;
    uint8_t disks;
    char genre[10], year[5];
    uint8_t category, favourite;
};

/* Parse exactly length bytes without requiring a trailing NUL. Return the
 * record count or -1 on malformed input/capacity overflow. On failure, ignore
 * all output records, including any parsed before the bad line. */
int alf_catalog_parse(const char *text, size_t length, struct alf_catalog_game *games, size_t capacity);

enum alf_catalog_read_result {
    ALF_CATALOG_NOT_READ, ALF_CATALOG_READ, ALF_CATALOG_IO,
    ALF_CATALOG_FAT, ALF_CATALOG_MISSING, ALF_CATALOG_SIZE, ALF_CATALOG_SCAN_LIMIT
};

/* Reader fills one 512-byte USB sector, returning zero on success. */
typedef int (*alf_sector_reader)(void *context, uint32_t lba, uint8_t *sector);
/* name is the raw FAT 8+3 name (11 bytes, space-padded, no dot). The output
 * is not NUL-terminated; length is set only after a complete read. The root
 * scan is bounded, so SCAN_LIMIT means the file may exist beyond the scan. */
enum alf_catalog_read_result alf_catalog_read(alf_sector_reader read_sector, void *context,
                                               const char name[11], char *text, size_t capacity, size_t *length);

#endif
