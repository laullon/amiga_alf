#ifndef ALF_CATALOG_H
#define ALF_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#define ALF_CATALOG_BYTES (512ul * 1024ul)
#define ALF_CATALOG_LINE_BYTES 128

/* ALF3 record. crc covers cylinder zero; sample_crc covers the mandatory
 * 512-byte sector at sample_sector. UI metadata and initial favourite are
 * present in every record; an omitted year is displayed as '-'. */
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
    ALF_CATALOG_FAT, ALF_CATALOG_MISSING, ALF_CATALOG_SIZE, ALF_CATALOG_SCAN_LIMIT, ALF_CATALOG_INVALID, ALF_CATALOG_MEMORY, ALF_CATALOG_CACHED
};

/* Incremental parser: bounded line storage, no whole-library text copy.
 * Feed accepts arbitrary sector boundaries and never retains input pointers.
 * Complete lines are consumed directly; only split lines use line[]. Finish
 * validates the final line. The buffer may be reused immediately after feed. */
struct alf_catalog_parser {
    struct alf_catalog_game *games;
    size_t capacity, count, used;
    unsigned int header, failed;
    char line[ALF_CATALOG_LINE_BYTES];
};
void alf_catalog_begin(struct alf_catalog_parser *parser, struct alf_catalog_game *games, size_t capacity);
int alf_catalog_feed(void *context, const uint8_t *bytes, size_t length);
int alf_catalog_finish(struct alf_catalog_parser *parser);

/* Reader fills one 512-byte USB sector, returning zero on success. */
typedef int (*alf_sector_reader)(void *context, uint32_t lba, uint8_t *sector);
/* name is the raw FAT 8+3 name (11 bytes, space-padded, no dot). The output
 * is not NUL-terminated; length is set only after a complete read. The root
 * scan is bounded, so SCAN_LIMIT means the file may exist beyond the scan. */
enum alf_catalog_read_result alf_catalog_read(alf_sector_reader read_sector, void *context,
                                               const char name[11], char *text, size_t capacity, size_t *length);

/* Consumer: zero continues, negative rejects, positive accepts a prefix and
 * stops successfully. This lets a cache hit read only the source header. */
typedef int (*alf_catalog_consumer)(void *context, const uint8_t *bytes, size_t length);
enum alf_catalog_read_result alf_catalog_read_stream(alf_sector_reader read_sector, void *context,
    const char name[11], size_t capacity, alf_catalog_consumer consume, void *consumer_context);

#endif
