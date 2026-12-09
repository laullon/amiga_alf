#include "alf_catalog.h"
#include <assert.h>
#include <string.h>

enum { PARTITION = 2048, FAT = PARTITION + 32, DATA = FAT + 1100 };
struct disk {
    uint8_t mbr[512], bpb[512], fat[512], root[512], tail[512], first[512], second[512];
};

static void put16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put32(uint8_t *p, uint32_t value)
{
    put16(p, (uint16_t)value);
    put16(p + 2, (uint16_t)(value >> 16));
}

static int read_sector(void *context, uint32_t lba, uint8_t *out)
{
    struct disk *disk = context;
    const uint8_t *block;
    switch (lba) {
    case 0: block = disk->mbr; break;
    case PARTITION: block = disk->bpb; break;
    case FAT: block = disk->fat; break;
    case DATA: block = disk->root; break;
    case DATA + 2: block = disk->tail; break;
    case DATA + 3: block = disk->first; break;
    case DATA + 7: block = disk->second; break;
    default: return -1;
    }
    memcpy(out, block, 512);
    return 0;
}

int main(void)
{
    static const char header[] = "ALF1\r\nAnother World|AWORLD|DISK1.ADF|2|4c3fbb82\r\n";
    static const char next[] = "R-Type||RTYPE.ADF|1|3aae9ebe";
    struct disk disk = {0};
    struct alf_catalog_game games[2];
    char file[1024];
    size_t i, length, size = 512 + sizeof(next) - 1;

    put16(disk.mbr + 510, 0xaa55);
    disk.mbr[450] = 0x0c;
    put32(disk.mbr + 454, PARTITION);
    put32(disk.mbr + 458, 69000);
    put16(disk.bpb + 11, 512);
    disk.bpb[13] = 1;
    put16(disk.bpb + 14, 32);
    disk.bpb[16] = 2;
    put32(disk.bpb + 32, 69000);
    put32(disk.bpb + 36, 550);
    put32(disk.bpb + 44, 2);
    put16(disk.bpb + 510, 0xaa55);

    put32(disk.fat + 2 * 4, 4);
    put32(disk.fat + 5 * 4, 9);
    for (i = 0; i < sizeof(disk.root); i += 32)
        disk.root[i] = 0xe5;
    memcpy(disk.tail, "ALFCAT  TXT", 11);
    disk.tail[11] = 0x20;
    put16(disk.tail + 26, 5);
    put32(disk.tail + 28, size);
    memset(disk.first, '\n', sizeof(disk.first));
    memcpy(disk.first, header, sizeof(header) - 1);
    memcpy(disk.second, next, sizeof(next) - 1);

    assert(alf_catalog_read(read_sector, &disk, "ALFCAT  TXT", file, sizeof(file), &length) == ALF_CATALOG_READ);
    assert(length == size);
    assert(alf_catalog_parse(file, length, games, 2) == 2);
    assert(strcmp(games[0].title, "Another World") == 0 && games[0].disks == 2);
    assert(strcmp(games[0].folder, "AWORLD") == 0 && games[0].crc == 0x4c3fbb82u);
    assert(strcmp(games[1].image, "RTYPE.ADF") == 0 && !games[1].folder[0]);
    assert(alf_catalog_parse(file, length, games, 1) == -1);
    file[0] = 'B';
    assert(alf_catalog_parse(file, length, games, 2) == -1);
    assert(alf_catalog_read(read_sector, &disk, "ALFCAT  TXT", file, 512, &length) == ALF_CATALOG_SIZE);
    put32(disk.fat + 5 * 4, 0x0fffffffu);
    assert(alf_catalog_read(read_sector, &disk, "ALFCAT  TXT", file, sizeof(file), &length) == ALF_CATALOG_FAT);
    memcpy(disk.tail, "ALFSPEEDTXT", 11);
    put32(disk.fat + 5 * 4, 9);
    assert(alf_catalog_read(read_sector, &disk, "ALFSPEEDTXT", file, sizeof(file), &length) == ALF_CATALOG_READ);
    assert(length == size);
    disk.tail[0] = 0;
    assert(alf_catalog_read(read_sector, &disk, "ALFCAT  TXT", file, sizeof(file), &length) == ALF_CATALOG_MISSING);
    return 0;
}
