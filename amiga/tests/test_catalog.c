#include "alf_catalog.h"
#include <assert.h>
#include <string.h>

enum { PARTITION = 2048, FAT = PARTITION + 32, DATA = FAT + 1100 };
struct disk {
    uint8_t mbr[512], bpb[512], fat[512], root[512], tail[512], first[512], second[512];
};

struct scan_disk {
    uint8_t mbr[512], bpb[512], fat[1024];
    unsigned int catalog_sector;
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

static int read_scan_sector(void *context, uint32_t lba, uint8_t *out)
{
    struct scan_disk *disk = context;
    unsigned int index;
    static const char contents[] = "ALF1\nGame|GAME|DISK1.ADF|1|12345678\n";
    if (lba == 0)
        memcpy(out, disk->mbr, 512);
    else if (lba == PARTITION)
        memcpy(out, disk->bpb, 512);
    else if (lba >= FAT && lba < FAT + 2)
        memcpy(out, disk->fat + (lba - FAT) * 512, 512);
    else if (lba == DATA + 129) {
        memset(out, 0, 512);
        memcpy(out, contents, sizeof(contents) - 1);
    } else if (lba >= DATA && lba < DATA + 129) {
        index = (unsigned int)(lba - DATA);
        memset(out, 0xe5, 512);
        if (index == disk->catalog_sector) {
            memset(out, 0, 32);
            memcpy(out, "ALFCAT  TXT", 11);
            out[11] = 0x20;
            put16(out + 26, 131);
            put32(out + 28, sizeof(contents) - 1);
        }
    } else {
        return -1;
    }
    return 0;
}

static void set_fat_entry(struct scan_disk *disk, unsigned int cluster, uint32_t value)
{
    put32(disk->fat + cluster * 4, value);
}

static void init_scan_disk(struct scan_disk *disk, unsigned int catalog_sector)
{
    unsigned int cluster;
    memset(disk, 0, sizeof(*disk));
    disk->catalog_sector = catalog_sector;
    put16(disk->mbr + 510, 0xaa55);
    disk->mbr[450] = 0x0c;
    put32(disk->mbr + 454, PARTITION);
    put32(disk->mbr + 458, 69000);
    put16(disk->bpb + 11, 512);
    disk->bpb[13] = 1;
    put16(disk->bpb + 14, 32);
    disk->bpb[16] = 2;
    put32(disk->bpb + 32, 69000);
    put32(disk->bpb + 36, 550);
    put32(disk->bpb + 44, 2);
    put16(disk->bpb + 510, 0xaa55);
    for (cluster = 2; cluster < 130; cluster++)
        set_fat_entry(disk, cluster, cluster + 1);
    set_fat_entry(disk, 130, 0x0fffffffu);
}

/* ALF3 keeps launch verification while adding the original UI's metadata. */
static void test_metadata(void)
{
    static const char *valid[] = {
        "ALF3\nGame|GAME|DISK1.ADF|2|12345678|22|abcdef01|ACTION|1991|1\n",
        "ALF3\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01|RACING||0\n",
        "ALF2\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01\n"
    };
    static const char *invalid[] = {
        "ALF3\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01||1991|0\n",
        "ALF3\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01|action|1991|0\n",
        "ALF3\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01|ACTION|199|0\n",
        "ALF3\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01|ACTION|1991|2\n",
        "ALF2\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01|ACTION|1991|0\n"
    };
    struct alf_catalog_game game;
    unsigned int i;
    assert(alf_catalog_parse(valid[0], strlen(valid[0]), &game, 1) == 1);
    assert(!strcmp(game.genre, "ACTION") && !strcmp(game.year, "1991"));
    assert(game.category == 1 && game.favourite == 1 && game.sample_sector == 22);
    assert(alf_catalog_parse(valid[1], strlen(valid[1]), &game, 1) == 1);
    assert(game.category == 2 && !game.favourite && !strcmp(game.year, "-"));
    assert(alf_catalog_parse(valid[2], strlen(valid[2]), &game, 1) == 1);
    assert(!game.category && !game.favourite && !strcmp(game.genre, "-"));
    for (i = 0; i < sizeof(invalid)/sizeof(invalid[0]); i++)
        assert(alf_catalog_parse(invalid[i], strlen(invalid[i]), &game, 1) == -1);
}

int main(void)
{
    static const char header[] = "ALF1\r\nAnother World|AWORLD|DISK1.ADF|2|4c3fbb82\r\n";
    static const char next[] = "R-Type||RTYPE.ADF|1|3aae9ebe";
    struct disk disk = {0};
    struct alf_catalog_game games[2];
    char file[1024];
    size_t i, length, size = 512 + sizeof(next) - 1;

    test_metadata();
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
    {
        static const char sampled[] = "ALF2\nGame|GAME|DISK1.ADF|2|12345678|22|abcdef01\n";
        assert(alf_catalog_parse(sampled, sizeof(sampled) - 1, games, 2) == 1);
        assert(games[0].sample_sector == 22 && games[0].sample_crc == 0xabcdef01u);
        assert(alf_catalog_parse("ALF2\nGame|GAME|DISK1.ADF|2|12345678|1760|abcdef01\n",
                                 sizeof("ALF2\nGame|GAME|DISK1.ADF|2|12345678|1760|abcdef01\n") - 1,
                                 games, 2) == -1);
    }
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
    {
        struct scan_disk large_root;
        init_scan_disk(&large_root, 127);
        assert(alf_catalog_read(read_scan_sector, &large_root, "ALFCAT  TXT", file,
                                sizeof(file), &length) == ALF_CATALOG_READ);
        init_scan_disk(&large_root, 128);
        assert(alf_catalog_read(read_scan_sector, &large_root, "ALFCAT  TXT", file,
                                sizeof(file), &length) == ALF_CATALOG_SCAN_LIMIT);
    }
    return 0;
}
