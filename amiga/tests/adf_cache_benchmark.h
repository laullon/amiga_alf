#ifndef ALF_ADF_CACHE_BENCHMARK_H
#define ALF_ADF_CACHE_BENCHMARK_H
#include "alf_catalog.h"

/* Emulator-only, read-only experiment. Not the persistent cache contract.
 * Every timing is a difference of PAL scanline samples, nominally 64 us.
 * Keep field order synchronized with the host runner's checked report schema. */
#ifndef ALF_ADF_CACHE_GAMES
#define ALF_ADF_CACHE_GAMES 4096u
#endif
struct IOStdReq;
struct alf_cache_benchmark_report {
    uint32_t magic, failure, records, payload_bytes, read_bytes, read_calls;
    uint32_t read_lines, copy_lines, crc_lines, validate_lines, load_lines;
    uint32_t bind_lines, model_lines, draw_lines, splash_lines, startup_lines;
    uint32_t source_slot, source_generation, free_chip, free_public, canaries;
    uint32_t verified_entries, allocation_lines, header_lines;
    uint32_t targets_verified, records_address;
    uint32_t check_cases, check_failure, body_crc_checked, source_calls;
    uint32_t stored_bytes, codec, unpack_lines;
};
int alf_cache_check_vectors(int exhaustive, uint32_t *checks);
struct alf_launch_target;
extern struct alf_cache_benchmark_report alf_cache_benchmark;
int alf_benchmark_targets_ok(const struct alf_launch_target *, const struct alf_catalog_game *);
struct alf_cache_write_report {
    uint32_t magic, failure, verified_bytes, source_slot, generation, records;
    uint32_t read_calls, write_calls, read_bytes, write_bytes;
};
extern struct alf_cache_write_report alf_cache_write_report;
void alf_benchmark_write_adf(struct IOStdReq *, struct alf_catalog_game *, uint32_t (*)(void));
int alf_benchmark_read_adf(struct IOStdReq *, struct alf_catalog_game *,
                           uint32_t (*clock)(void));
#endif
