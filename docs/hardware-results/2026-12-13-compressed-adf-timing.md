# Compressed saved-library startup on the real Amiga — 2026-12-13

The two F10 photographs show **STARTUP / SAVED LIBRARY** and **25.20 seconds**.
All 20 timing buckets sum exactly to 1,260 nominal 20 ms ticks. The previous
uncompressed saved-cache result was 28.96 seconds: **3.76 seconds / 13.0% saved**.
See the [complete timing and counter transcription](2026-12-13-compressed-adf-timing.json)
and [preceding raw-cache report](2026-12-13-saved-library-timing.md).
Original photographs remain local; their filenames and SHA-256 hashes are recorded.

## Where compression helped

| Exclusive phase/group | Previous raw ADF | Compressed ADF | Change |
| --- | ---: | ---: | ---: |
| ADF READ / CACHE | 13.34 s | 7.40 s | -5.94 s |
| LZ4 DECRUNCH | 0.00 s | 2.28 s | +2.28 s |
| RECORDS / PARSER | 1.92 s | 1.90 s | -0.02 s |
| MODEL / SPLASH END | 5.86 s | 5.88 s | +0.02 s |
| All other phases | 7.84 s | 7.74 s | -0.10 s |
| **Measured startup** | **28.96 s** | **25.20 s** | **-3.76 s** |

Compression saves 5.94 seconds in the read bucket and spends 2.28 seconds
decrunching, a net 3.66-second saving for those two buckets. The remaining phases
account for the other 0.10 seconds. Record validation and setup remain essentially
unchanged. The decrunch time is close to the KS1.3 emulator's 2.229 seconds;
its 19.024-second startup excludes the real Gotek identifier exchange, so it is
not a directly comparable whole-startup hardware target.

The assumed workload is the last installed 3,145-game genre catalog: 232,730
expanded record bytes, stored as 112,640 sector-aligned compressed bytes. Those
sizes come from the verified deployment record, not the photographs. Neither
page displays a game count, source ID or image revision. The prior raw run was
also attributed to that deployment lineage. This is a practical before/after
single-run comparison, not a controlled repeated-run hardware average.

The timing scope is splash setup through completed first-menu draw/WaitBlit.
Earlier boot loading and screen opening are excluded. As before, ADF READ / CACHE
includes ordinary trackdisk decoding and auxiliary reads such as saved preferences;
it is not an isolated cache-body transfer measurement.

## What the counters establish

The source check issued five sector requests, four SET LBA attempts, five status
captures and four data captures. One request reused a captured Direct Access
window. It fetched one catalog file sector (512 bytes) and fed **zero parser
bytes**, with zero source blocks verified. This agrees with the displayed saved
library outcome: the source identifier was checked and the existing ADF cache
used without importing the full USB catalog.

COMPRESSED INPUT BYTES = 512 counts the USB source prefix. It does **not** count
the 112,640-byte prepared ADF body. Likewise VERIFIED BLOCKS = 0 concerns the
source ALZ2 block checker, while LZ4 DECRUNCH = 2.28 s includes prepared-cache
decompression. These counters and timers have different scopes in the current
code (`alf_fat32.c`, `alf_packed.c`, `alf_catalog_cache.c`, and `transport.c`).
BLOCK CRC32 = 0.00 s agrees with the accepted no-body-CRC cache-hit path; small
metadata/preference checks are accounted elsewhere.

DMA timeouts, ACK retries and decode failures are all **zero**. Both seek counters
are 255. This startup provides no sign of transport retry overhead; it does not
establish launch, swapping, favourites or recovery behavior beyond the recorded
startup. A captured-window cache hit is separate from the saved-library cache hit.

## Next target

The remaining **5.88-second MODEL / SPLASH END** phase is now close to the
7.40-second ADF-read phase. It includes catalog binding, preference restoration
and application, category/filter construction, and splash teardown. Nested ADF
read DoIO time is charged to ADF READ / CACHE. Per-game favourite identity/hash
lookups are a plausible contributor, but their cost has not been isolated.

Next split that phase into binding, preference load/control, applying overrides,
UI category/filter initialization, and splash teardown. Preserve exclusive timing
and compare with a small fixture first, then the current full catalog/preferences.
If preference application dominates, optimize that measured path while preserving
exact identities, ON/OFF overrides, tombstones and collision handling. Do not
attribute the whole 5.88 seconds to favourites before measuring it.

Further record-validation/decrunch/ADF-read work remains possible after that
split. No code change, firmware change or new hardware transfer is justified just
by an assumed USB limitation. No runtime, ADF, USB, firmware, ROM or release ZIP
was changed while recording these results. Physical interaction, native C-encoder
refresh/reload and repeated-run timing remain separate checks.
