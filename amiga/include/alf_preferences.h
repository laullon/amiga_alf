#ifndef ALF_PREFERENCES_H
#define ALF_PREFERENCES_H
#include "alf_catalog_cache.h"
/* Exact short folder + ADF stem identities. Separate from catalog records so
 * title/order/genre edits, cache refreshes and F9 preserve user overrides. */
#define ALF_PREF_PAGES 147u
#define ALF_PREF_PER_PAGE 28u
#define ALF_PREF_SLOTS (ALF_PREF_PAGES * ALF_PREF_PER_PAGE)
#define ALF_PREF_BITS 19u
#define ALF_PREF_DATA0 78848ul
#define ALF_PREF_BANK_BYTES (ALF_PREF_PAGES * 512ul)
#define ALF_PREF_ROOT0 236544ul
#define ALF_PREF_ROOT1 242176ul
struct alf_preferences {
    uint8_t pages[ALF_PREF_PAGES][512];
    uint8_t used[ALF_PREF_BITS], side[ALF_PREF_BITS], dirty[ALF_PREF_BITS];
    uint32_t generation, revision[ALF_PREF_PAGES];
    int root, blocked;
};
/* Immutable worker snapshot. Only the UI prepares/finishes it; background I/O
 * never touches mutable preference pages. Revision checks retain newer edits. */
struct alf_preferences_job {
    uint8_t page[512], header[512];
    uint32_t page_offset, root_offset, generation, revision;
    unsigned int index, side, root;
};
int alf_preferences_prepare(const struct alf_preferences *, struct alf_preferences_job *);
int alf_preferences_write_job(const struct alf_preferences_job *, const struct alf_cache_io *);
void alf_preferences_finish(struct alf_preferences *, const struct alf_preferences_job *, int result);
void alf_preferences_init(struct alf_preferences *);
int alf_preferences_load(struct alf_preferences *, const struct alf_cache_io *);
/* get: 1 override found, 0 inherit catalog default; set: 1 changed, 0 no-op,
 * -1 bad key/full. Saves write at most one page + one root, never the catalog. */
int alf_preferences_get(const struct alf_preferences *, const char *folder, const char *image, unsigned int *favourite);
int alf_preferences_set(struct alf_preferences *, const char *folder, const char *image, unsigned int favourite);
int alf_preferences_pending(const struct alf_preferences *);
int alf_preferences_save_one(struct alf_preferences *, const struct alf_cache_io *);
int alf_preferences_write_allowed(uint32_t offset, size_t length);
#endif
