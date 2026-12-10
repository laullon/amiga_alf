/* Read prepared records from actual virtual floppy sectors using KS1.3 I/O.
 * No embedded catalog, Direct Access, raw controller driver or new assembly.
 * The host serializes explicit big-endian fields. Static layout checks permit
 * a bulk copy into inline native records without pointers or ABI padding.
 */
#include "adf_cache_benchmark.h"
#include "alf_adf.h"
#include "../flashfloppy/transport.h"
#include <stddef.h>
#include <exec/memory.h>
#include <devices/trackdisk.h>
#include <proto/exec.h>

enum { CACHE_OFFSET = 8 * 22 * 512, RECORD_BYTES = 74, RECORDS = 4096,
       CHUNK_BYTES = 22 * 512, GUARD_BYTES = 8 };
typedef char check_record_size[sizeof(struct alf_catalog_game) == RECORD_BYTES ? 1 : -1];
typedef char check_crc_offset[offsetof(struct alf_catalog_game, crc) == 46 ? 1 : -1];
typedef char check_sample_offset[offsetof(struct alf_catalog_game, sample_crc) == 50 ? 1 : -1];
typedef char check_sector_offset[offsetof(struct alf_catalog_game, sample_sector) == 54 ? 1 : -1];
typedef char check_genre_offset[offsetof(struct alf_catalog_game, genre) == 57 ? 1 : -1];
typedef char check_favourite_offset[offsetof(struct alf_catalog_game, favourite) == 73 ? 1 : -1];
struct alf_cache_benchmark_report alf_cache_benchmark = { .magic = 0x41444331 };

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
        | ((uint32_t)p[2] << 8) | p[3];
}
static int read_chip(struct IOStdReq *io, uint8_t *buffer, uint32_t offset,
                       uint32_t size, uint32_t (*clock)(void))
{
    uint32_t start = clock();
    io->io_Command = CMD_READ;
    io->io_Data = buffer;
    io->io_Offset = offset;
    io->io_Length = size;
    int error = DoIO((struct IORequest *)io);
    alf_cache_benchmark.read_lines += clock() - start;
    alf_cache_benchmark.read_calls++;
    alf_cache_benchmark.read_bytes += io->io_Actual;
    return error || io->io_Actual != size;
}
/* Check a bounded, NUL-terminated ASCII string. All stored tails are required
 * zero: this fixture has one canonical representation and no uninitialized data. */
static int text_ok(const char *text, unsigned int size, int empty)
{
    unsigned int at = 0;
    while (at < size && text[at]) {
        if ((unsigned char)text[at] < 32 || (unsigned char)text[at] > 126) return 0;
        at++;
    }
    if (at == size || (!at && !empty)) return 0;
    while (at < size) if (text[at++]) return 0;
    return 1;
}

int alf_benchmark_read_adf(struct IOStdReq *io, struct alf_catalog_game *games,
                           uint32_t (*clock)(void))
{
    struct alf_cache_benchmark_report *r = &alf_cache_benchmark;
    uint32_t start = clock(), measured, position = 0;
    uint8_t *bytes = (uint8_t *)games;
    r->records_address = (uint32_t)games;
    uint8_t *chip = AllocMem(CHUNK_BYTES, MEMF_CHIP);
    if (!chip) { r->failure = __LINE__; return -1; }
    /* The caller allocated eight extra bytes before/after the record array. */
    for (unsigned int i = 0; i < GUARD_BYTES; i++) {
        bytes[(int)i-GUARD_BYTES] = 0xa5;
        bytes[RECORDS * RECORD_BYTES + i] = 0x5a;
    }
    measured = clock();
    io->io_Command = CMD_CLEAR;
    if (DoIO((struct IORequest *)io) || read_chip(io, chip, CACHE_OFFSET, 512, clock)) {
        r->failure = __LINE__; goto done;
    }
    static const char magic[] = "ALFCB001";
    for (unsigned int i = 0; i < 8; i++) if (chip[i] != magic[i]) {
        r->failure = __LINE__; goto done;
    }
    if (be32(chip+8) != 1 || be32(chip+12) != RECORD_BYTES
        || be32(chip+16) != RECORDS || be32(chip+20) != RECORDS * RECORD_BYTES
        || be32(chip+28) || alf_adf_crc(chip, 508) != be32(chip+508)) {
        r->failure = __LINE__; goto done;
    }
    r->records = be32(chip+16);
    r->payload_bytes = be32(chip+20);
    r->expected_crc = be32(chip+24);
    r->header_lines = clock() - measured;
    while (position < r->payload_bytes) {
        uint32_t take = r->payload_bytes - position;
        if (take > CHUNK_BYTES) take = CHUNK_BYTES;
        /* The complete raw payload is exactly 592 sectors. Preserve the OS
         * track cache between adjacent requests; clear only before this run. */
        if (read_chip(io, chip, CACHE_OFFSET + 512 + position, take, clock)) {
            r->failure = __LINE__; goto done;
        }
        measured = clock();
        CopyMem(chip, bytes + position, take);
        r->copy_lines += clock() - measured;
        position += take;
    }
    measured = clock();
    r->actual_crc = alf_adf_crc(bytes, r->payload_bytes); /* Shipping plain-C table loop. */
    r->crc_lines = clock() - measured;
    if (r->actual_crc != r->expected_crc) { r->failure = __LINE__; goto done; }
    measured = clock();
    for (unsigned int i = 0; i < RECORDS; i++) {
        const struct alf_catalog_game *g = &games[i];
        if (!text_ok(g->title, sizeof(g->title), 0)
            || !text_ok(g->folder, sizeof(g->folder), 1)
            || !text_ok(g->image, sizeof(g->image), 0)
            || !text_ok(g->genre, sizeof(g->genre), 0)
            || !text_ok(g->year, sizeof(g->year), 0)
            || !g->disks || g->disks > 99 || g->sample_sector < 22
            || g->sample_sector >= 1760 || g->category > 2 || g->favourite > 1) {
            r->failure = __LINE__; goto done;
        }
        r->verified_entries++;
    }
    for (unsigned int i = 0; i < GUARD_BYTES; i++) {
        if (bytes[(int)i-GUARD_BYTES] != 0xa5 || bytes[RECORDS * RECORD_BYTES+i] != 0x5a) {
            r->failure = __LINE__; goto done;
        }
    }
    r->canaries = 1;
    r->validate_lines = clock() - measured;
done:
    /* Stop the motor after the completed read, retaining CRC/check results.
     * This is a read-only experiment: neither CMD_WRITE nor UPDATE is issued. */
    io->io_Command = TD_MOTOR;
    io->io_Length = 0;
    DoIO((struct IORequest *)io);
    io->io_Data = 0;
    FreeMem(chip, CHUNK_BYTES);
    r->load_lines = clock() - start;
    r->free_chip = AvailMem(MEMF_CHIP);
    r->free_public = AvailMem(MEMF_PUBLIC);
    return r->failure ? -1 : (int)r->records;
}

/* Verify every prepared record's actual UI-to-launch mapping after timing.
 * Passing targets across a translation unit also keeps the production-sized
 * 4096-entry target array live: the optimizer must not remove unused emulator
 * stores and accidentally make this benchmark's 1 MiB allocation easier. */
int alf_benchmark_targets_ok(const struct alf_launch_target *targets,
                             const struct alf_catalog_game *games)
{
    for (unsigned int i = 0; i < RECORDS; i++) {
        if (targets[i].name != games[i].image || targets[i].folder != games[i].folder
            || targets[i].cylinder_crc != games[i].crc
            || targets[i].sample_sector != games[i].sample_sector
            || targets[i].sample_crc != games[i].sample_crc) return 0;
    }
    alf_cache_benchmark.targets_verified = RECORDS;
    return 1;
}
