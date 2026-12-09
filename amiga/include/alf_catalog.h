#ifndef ALF_CATALOG_H
#define ALF_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#define ALF_CATALOG_BYTES 4096

struct alf_catalog_game {
    char title[24], folder[9], image[13];
    uint32_t crc;
    uint8_t disks;
};

int alf_catalog_parse(const char *text, size_t length, struct alf_catalog_game *games, size_t capacity);

enum alf_catalog_read_result {
    ALF_CATALOG_NOT_READ, ALF_CATALOG_READ, ALF_CATALOG_IO,
    ALF_CATALOG_FAT, ALF_CATALOG_MISSING, ALF_CATALOG_SIZE
};

typedef int (*alf_sector_reader)(void *context, uint32_t lba, uint8_t *sector);
enum alf_catalog_read_result alf_catalog_read(alf_sector_reader read_sector, void *context,
                                               const char name[11], char *text, size_t capacity, size_t *length);

#endif
