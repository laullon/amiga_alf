#ifndef ALF_CATALOG_CACHE_H
#define ALF_CATALOG_CACHE_H
#include "alf_catalog.h"

#define ALF_CACHE_BLOCK 16384u
#define ALF_CACHE_BLOCKS 19u
#define ALF_CACHE_RAW 0u
#define ALF_CACHE_LZ4 1u
#define ALF_CACHE_ID_BYTES 32u
#define ALF_CACHE_MAX_GAMES 4096u
#define ALF_CACHE_RECORD_BYTES 74u
#define ALF_CACHE_DESCRIPTOR0 (6ul * 22ul * 512ul)
#define ALF_CACHE_DESCRIPTOR1 (ALF_CACHE_DESCRIPTOR0 + 11ul * 512ul)
#define ALF_CACHE_DATA0 (24ul * 22ul * 512ul)
#define ALF_CACHE_STRIDE (27ul * 22ul * 512ul)
#define ALF_CACHE_IMAGE_BYTES 901120ul

struct alf_cache_descriptor {
    unsigned int valid, slot;
    uint32_t count, bytes, generation, codec, stored_bytes, blocks;
    uint16_t block_bytes[ALF_CACHE_BLOCKS];
    uint8_t id[ALF_CACHE_ID_BYTES];
};
enum alf_cache_stage { ALF_CACHE_LOADING, ALF_CACHE_SAVING };
/* Device callbacks return zero on success. Requests are sector aligned.
 * sync must flush dirty writes and invalidate read caches before readback.
 * Missing write/sync callbacks mean read-only. No callbacks are asynchronous. */
struct alf_cache_io {
    void *context;
    int (*read)(void *, uint32_t, void *, size_t);
    int (*write)(void *, uint32_t, const void *, size_t);
    int (*sync)(void *);
    int (*clear)(void *);
    void (*stage)(void *, enum alf_cache_stage);
    uint32_t (*clock)(void); /* optional benchmark observer, no drive timing */
    uint32_t *validation_ticks;
    /* Optional bounded temporary storage. Missing/failed allocation permits
     * raw saves; a compressed hit falls back through the source controller. */
    void *(*allocate)(size_t);
    void (*release)(void *, size_t);
    uint32_t *unpack_ticks;
    /* Optional task-context observer; completed prepared records, not elapsed
     * time or an estimate. Never called while a device request is pending. */
    void (*progress)(void *,size_t,size_t);
};
enum alf_cache_outcome { ALF_CACHE_NONE, ALF_CACHE_HIT, ALF_CACHE_CREATED, ALF_CACHE_UNSAVED };
struct alf_cache_report {
    uint32_t outcome, count, source_calls, rebuilt_bad_cache, verified_bytes, slot, generation;
    uint8_t id[ALF_CACHE_ID_BYTES];
    uint32_t codec, stored_bytes;
};
/* A source first checks its small host-generated ID. Return CACHED with a
 * matching slot to avoid the full transfer; otherwise fill validated records.
 * NULL descriptors explicitly require a full refresh. IDs are freshness labels,
 * never a substitute for validating a newly imported catalog. */
typedef enum alf_catalog_read_result (*alf_cache_source)(void *,
    const struct alf_cache_descriptor *, struct alf_catalog_game *, size_t,
    size_t *, uint8_t id[ALF_CACHE_ID_BYTES], int *slot);

uint32_t alf_cache_descriptor_offset(unsigned int slot);
uint32_t alf_cache_data_offset(unsigned int slot);
int alf_cache_header_decode(const uint8_t[512], unsigned int, struct alf_cache_descriptor *);
void alf_cache_header_encode(uint8_t[512], unsigned int, uint32_t, uint32_t, const uint8_t[ALF_CACHE_ID_BYTES]);
int alf_cache_scan(const struct alf_cache_io *, struct alf_cache_descriptor[2]);
int alf_cache_match(const struct alf_cache_descriptor[2], const uint8_t[ALF_CACHE_ID_BYTES]);
int alf_cache_load(const struct alf_cache_io *, const struct alf_cache_descriptor *, struct alf_catalog_game *, size_t);
int alf_cache_store(const struct alf_cache_io *, const struct alf_cache_descriptor[2],
    const uint8_t[ALF_CACHE_ID_BYTES], struct alf_catalog_game *, size_t, size_t, uint32_t *verified);
enum alf_catalog_read_result alf_cache_library(const struct alf_cache_io *, alf_cache_source, void *,
    struct alf_catalog_game *, size_t, int force, struct alf_cache_report *);
#endif
