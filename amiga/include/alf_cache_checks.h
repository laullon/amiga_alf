#ifndef ALF_CACHE_CHECKS_H
#define ALF_CACHE_CHECKS_H
#include "alf_catalog.h"

/* IEEE reflected CRC-32, identical to alf_adf_crc/zlib. Byte reads permit any
 * input alignment and never read outside length; NULL is allowed for length 0.
 * Uses 3 KiB immutable extra tables, no heap, assembly or global mutable state. */
uint32_t alf_cache_crc32(const uint8_t *bytes, size_t length);

/* Same checks as the initial prepared-ADF benchmark: printable bounded fields,
 * required NUL and zero padding, scalar ranges. Return the number of records
 * before the first invalid one (count on success). This does not claim the
 * complete future persistent-cache grammar. Caller validates count/capacity.
 * NULL is permitted only with count 0. No records are modified or retained. */
size_t alf_cache_valid_prefix(const struct alf_catalog_game *games, size_t count);
#endif
