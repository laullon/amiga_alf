/* Read one short-name file in a FAT32 root. The transport only reads blocks. */
#include "alf_catalog.h"
#include "alf_profile.h"

/* Purpose counts include failed requests, rather than only successful reads. */
static int read_counted(alf_sector_reader reader, void *context, uint32_t lba,
                         uint8_t *block, enum alf_counter purpose)
{
#ifdef ALF_PROFILE_ENABLED
    alf_metrics.count[purpose]++;
#else
    (void)purpose;
#endif
    return reader(context, lba, block);
}
static int consume_timed(alf_catalog_consumer consume, void *context,
                          const uint8_t *block, size_t take)
{
#ifdef ALF_PROFILE_ENABLED
    alf_metrics.count[ALF_C_INPUT_BYTES] += take;
#endif
    /* The packed consumer times decrunch/CRC/parser separately. Its small
     * framing/copy overhead stays with the enclosing ownership bucket. */
    return consume(context, block, take);
}

#define SECTOR 512u
#define FAT_MASK UINT32_C(0x0fffffff)
#define FAT_END UINT32_C(0x0ffffff8)

struct volume {
    uint32_t fat, data, root, last;
    uint8_t cluster_sectors;
};

static uint16_t le16(const uint8_t *p)
{
    return p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t le32(const uint8_t *p)
{
    return le16(p) | ((uint32_t)le16(p + 2) << 16);
}

static int valid_cluster(const struct volume *volume, uint32_t cluster)
{
    return cluster >= 2 && cluster <= volume->last;
}

/* Validate layout arithmetic before converting volume-relative clusters to
 * absolute USB LBAs. Accept the active FAT selected by the BPB flags. */
static int read_bpb(const uint8_t *block, uint32_t start, uint32_t limit, struct volume *volume)
{
    uint32_t reserved = le16(block + 14);
    uint32_t total = le32(block + 32);
    uint32_t fat_size = le32(block + 36);
    unsigned int fats = block[16], spc = block[13], active = 0;
    uint16_t flags = le16(block + 40);
    uint32_t data_offset, clusters;

    if (le16(block + 510) != 0xaa55u || le16(block + 11) != SECTOR
        || !spc || spc > 128 || (spc & (spc - 1)) || !reserved || !fats
        || le16(block + 17) || le16(block + 19) || le16(block + 22)
        || !fat_size || total > limit || start > UINT32_MAX - total
        || total <= reserved || fat_size > (total - reserved) / fats)
        return 0;
    if (flags & 0x80) {
        active = flags & 15u;
        if (active >= fats)
            return 0;
    }
    data_offset = reserved + fats * fat_size;
    clusters = (total - data_offset) / spc;
    if (!clusters || clusters >= FAT_END - 2 || (clusters + 1) / 128 >= fat_size)
        return 0;
    volume->last = clusters + 1;
    volume->root = le32(block + 44);
    if (!valid_cluster(volume, volume->root))
        return 0;
    volume->cluster_sectors = spc;
    volume->fat = start + reserved + active * fat_size;
    volume->data = start + data_offset;
    return 1;
}

static enum alf_catalog_read_result open_volume(alf_sector_reader reader, void *context,
                                                 uint8_t *block, struct volume *volume)
{
    unsigned int i;
    if (read_counted(reader, context, 0, block, ALF_C_MBR))
        return ALF_CATALOG_IO;
    if (read_bpb(block, 0, UINT32_MAX, volume))
        return ALF_CATALOG_READ;
    if (le16(block + 510) != 0xaa55u)
        return ALF_CATALOG_FAT;
    for (i = 0; i < 4; i++) {
        const uint8_t *partition = block + 446 + 16 * i;
        uint32_t start = le32(partition + 8), length = le32(partition + 12);
        if ((partition[4] == 0x0b || partition[4] == 0x0c) && start && length) {
            if (read_counted(reader, context, start, block, ALF_C_BPB))
                return ALF_CATALOG_IO;
            return read_bpb(block, start, length, volume) ? ALF_CATALOG_READ : ALF_CATALOG_FAT;
        }
    }
    return ALF_CATALOG_FAT;
}

static uint32_t first_sector(const struct volume *volume, uint32_t cluster)
{
    return volume->data + (cluster - 2) * volume->cluster_sectors;
}

static int next_cluster(alf_sector_reader reader, void *context, const struct volume *volume,
                        uint8_t *block, uint32_t *cluster)
{
    uint32_t offset = *cluster * 4;
    if (read_counted(reader, context, volume->fat + offset / SECTOR, block, ALF_C_FAT))
        return 0;
    *cluster = le32(block + offset % SECTOR) & FAT_MASK;
    return 1;
}

/* Follow fragmented file clusters and stream only the directory entry size.
 * A bounded consumer avoids holding a second full catalog in A500 RAM. */
static enum alf_catalog_read_result read_file(alf_sector_reader reader, void *context,
                                               const struct volume *volume, uint8_t *block,
                                               uint32_t cluster, size_t length,
                                               alf_catalog_consumer consume, void *consumer_context)
{
    while (length) {
        unsigned int sector;
        if (!valid_cluster(volume, cluster))
            return ALF_CATALOG_FAT;
        for (sector = 0; sector < volume->cluster_sectors && length; sector++) {
            size_t take = length < SECTOR ? length : SECTOR;
            if (read_counted(reader, context, first_sector(volume, cluster) + sector, block, ALF_C_FILE))
                return ALF_CATALOG_IO;
            int consumed = consume_timed(consume, consumer_context, block, take);
            if (consumed < 0) return ALF_CATALOG_INVALID;
            if (consumed > 0) return ALF_CATALOG_READ;
            length -= take;
        }
        if (length && !next_cluster(reader, context, volume, block, &cluster))
            return ALF_CATALOG_IO;
    }
    return ALF_CATALOG_READ;
}

enum alf_catalog_read_result alf_catalog_read_stream(alf_sector_reader reader, void *context,
    const char name[11], size_t capacity, alf_catalog_consumer consume, void *consumer_context)
{
    struct volume volume;
    uint8_t block[SECTOR];
    uint32_t cluster;
    /* Bound directory work even for cyclic/corrupt chains. Exhausting this
     * budget is distinct from seeing the directory end marker. */
    unsigned int sectors_left = 128;
    enum alf_catalog_read_result rc = open_volume(reader, context, block, &volume);
    if (rc != ALF_CATALOG_READ)
        return rc;
    cluster = volume.root;

    while (valid_cluster(&volume, cluster)) {
        unsigned int sector;
        for (sector = 0; sector < volume.cluster_sectors; sector++) {
            unsigned int offset;
            if (!sectors_left--)
                return ALF_CATALOG_SCAN_LIMIT;
            if (read_counted(reader, context, first_sector(&volume, cluster) + sector, block, ALF_C_ROOT))
                return ALF_CATALOG_IO;
            for (offset = 0; offset < SECTOR; offset += 32) {
                const uint8_t *entry = block + offset;
                unsigned int i;
                if (!entry[0])
                    return ALF_CATALOG_MISSING;
                if (entry[0] == 0xe5 || (entry[11] & 0x18))
                    continue;
                for (i = 0; i < 11 && entry[i] == (uint8_t)name[i]; i++)
                    ;
                if (i == 11) {
                    uint32_t file_cluster = ((uint32_t)le16(entry + 20) << 16) | le16(entry + 26);
                    uint32_t file_size = le32(entry + 28);
                    if (!file_size || file_size > capacity)
                        return ALF_CATALOG_SIZE;
                    return read_file(reader, context, &volume, block, file_cluster & FAT_MASK,
                                     file_size, consume, consumer_context);
                }
            }
        }
        if (!next_cluster(reader, context, &volume, block, &cluster))
            return ALF_CATALOG_IO;
    }
    return cluster >= FAT_END ? ALF_CATALOG_MISSING : ALF_CATALOG_FAT;
}

/* Small host callers can still request raw text. The runtime streams directly
 * into parsed records; this adapter shares the same FAT validation path. */
struct text_output { char *text; size_t length; };
static int copy_text(void *context, const uint8_t *bytes, size_t length)
{
    struct text_output *output = context;
    size_t i;
    for (i = 0; i < length; i++) output->text[output->length++] = (char)bytes[i];
    return 0;
}
enum alf_catalog_read_result alf_catalog_read(alf_sector_reader reader, void *context,
    const char name[11], char *text, size_t capacity, size_t *length)
{
    struct text_output output = {text, 0};
    enum alf_catalog_read_result result = alf_catalog_read_stream(reader, context, name,
        capacity, copy_text, &output);
    *length = result == ALF_CATALOG_READ ? output.length : 0;
    return result;
}
