#include "alf_catalog.h"
#ifdef ALF_PROFILE_ENABLED
#include "alf_profile.h"
static uint32_t clock_tick(void) { static uint32_t tick; return tick++; }
#endif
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

static int accept_prefix(void *context, const uint8_t *bytes, size_t length)
{
    unsigned int *calls=context;(void)bytes;
    assert(length==512);(*calls)++;return 1;
}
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
    static const char contents[] = "ALF3\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01|UNKNOWN||0\n";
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

/* The single catalog format requires disk verification and UI fields. */
static void test_metadata(void)
{
    static const char *valid[] = {
        "ALF3\nGame|GAME|DISK1.ADF|2|12345678|22|abcdef01|ACTION|1991|1\n",
        "ALF3\nGame|GAME|DISK1.ADF|1|12345678|22|abcdef01|RACING||0\n",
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
    for (i = 0; i < sizeof(invalid)/sizeof(invalid[0]); i++)
        assert(alf_catalog_parse(invalid[i], strlen(invalid[i]), &game, 1) == -1);
}

static void test_streaming_boundaries(void)
{
    static struct alf_catalog_game games[4096];
    static const char text[] = "ALF3\r\nGame|GAME|DISK1.ADF|2|12345678|22|abcdef01|ACTION|1991|1\r\n";
    struct alf_catalog_parser parser;
    size_t split, i;
    /* Every possible chunk split, including CR/LF and numeric fields. */
    for (split = 0; split < sizeof(text); split++) {
        alf_catalog_begin(&parser, games, 4096);
        assert(!alf_catalog_feed(&parser, (const uint8_t *)text, split));
        assert(!alf_catalog_feed(&parser, (const uint8_t *)text + split, sizeof(text) - 1 - split));
        assert(alf_catalog_finish(&parser) == 1 && games[0].favourite);
    }
    alf_catalog_begin(&parser, games, 4096);
    assert(!alf_catalog_feed(&parser, (const uint8_t *)"ALF3\n", 5));
    for (i = 0; i < 4096; i++)
        assert(!alf_catalog_feed(&parser, (const uint8_t *)text + 6, sizeof(text) - 1 - 6));
    assert(alf_catalog_finish(&parser) == 4096);
    assert(alf_catalog_feed(&parser, (const uint8_t *)text + 6, sizeof(text) - 1 - 6) == -1);
    assert(alf_catalog_finish(&parser) == -1);
    alf_catalog_begin(&parser, games, 4096);
    for (i = 0; i < ALF_CATALOG_LINE_BYTES; i++)
        assert(!alf_catalog_feed(&parser, (const uint8_t *)"X", 1));
    assert(alf_catalog_feed(&parser, (const uint8_t *)"X", 1) == -1);
}

int main(void)
{
    static const char header[] = "ALF3\r\nAnother World|AWORLD|DISK1.ADF|2|4c3fbb82|22|abcdef01|ADVENTURE|1991|0\r\n";
    static const char next[] = "R-Type||RTYPE.ADF|1|3aae9ebe|22|abcdef01|ACTION|1989|0";
    struct disk disk = {0};
    struct alf_catalog_game games[2];
    char file[1024];
    size_t i, length, size = 512 + sizeof(next) - 1;

    test_metadata();
    test_streaming_boundaries();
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

#ifdef ALF_PROFILE_ENABLED
    alf_profile_begin(clock_tick, 0);
#endif
    assert(alf_catalog_read(read_sector, &disk, "ALFCAT  TXT", file, sizeof(file), &length) == ALF_CATALOG_READ);
    assert(length == size);
#ifdef ALF_PROFILE_ENABLED
    alf_profile_end();
    assert(alf_metrics.count[ALF_C_MBR] == 1 && alf_metrics.count[ALF_C_BPB] == 1);
    assert(alf_metrics.count[ALF_C_ROOT] == 2 && alf_metrics.count[ALF_C_FAT] == 2);
    assert(alf_metrics.count[ALF_C_FILE] == 2 && alf_metrics.count[ALF_C_INPUT_BYTES] == size);
    assert(alf_metrics.ticks[ALF_P_PARSE] == 0);
#endif
    {
        struct alf_catalog_parser parser;
        alf_catalog_begin(&parser, games, 2);
        assert(alf_catalog_read_stream(read_sector, &disk, "ALFCAT  TXT", sizeof(file),
            alf_catalog_feed, &parser) == ALF_CATALOG_READ);
        assert(alf_catalog_finish(&parser) == 2);
        alf_catalog_begin(&parser, games, 1);
        assert(alf_catalog_read_stream(read_sector, &disk, "ALFCAT  TXT", sizeof(file),
            alf_catalog_feed, &parser) == ALF_CATALOG_READ);
        assert(alf_catalog_finish(&parser) == -1); /* final record has no newline */
    }
    assert(alf_catalog_parse(file, length, games, 2) == 2);
    assert(strcmp(games[0].title, "Another World") == 0 && games[0].disks == 2);
    assert(strcmp(games[0].folder, "AWORLD") == 0 && games[0].crc == 0x4c3fbb82u);
    assert(strcmp(games[1].image, "RTYPE.ADF") == 0 && !games[1].folder[0]);
    assert(alf_catalog_parse(file, length, games, 1) == -1);
    {
        static const char sampled[] = "ALF3\nGame|GAME|DISK1.ADF|2|12345678|22|abcdef01|ACTION|1991|0\n";
        assert(alf_catalog_parse(sampled, sizeof(sampled) - 1, games, 2) == 1);
        assert(games[0].sample_sector == 22 && games[0].sample_crc == 0xabcdef01u);
        assert(alf_catalog_parse("ALF3\nGame|GAME|DISK1.ADF|2|12345678|1760|abcdef01|ACTION|1991|0\n",
                                 sizeof("ALF3\nGame|GAME|DISK1.ADF|2|12345678|1760|abcdef01|ACTION|1991|0\n") - 1,
                                 games, 2) == -1);
    }
    file[0] = 'B';
    assert(alf_catalog_parse(file, length, games, 2) == -1);
    assert(alf_catalog_read(read_sector, &disk, "ALFCAT  TXT", file, 512, &length) == ALF_CATALOG_SIZE);
    put32(disk.fat + 5 * 4, 0x0fffffffu);
    assert(alf_catalog_read(read_sector, &disk, "ALFCAT  TXT", file, sizeof(file), &length) == ALF_CATALOG_FAT);
    /* Even with a broken later FAT link, a successful header-only consumer
     * must stop after the first sector and never request the payload tail. */
    unsigned int prefix_calls=0;
    assert(alf_catalog_read_stream(read_sector,&disk,"ALFCAT  TXT",sizeof(file),
        accept_prefix,&prefix_calls)==ALF_CATALOG_READ && prefix_calls==1);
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
