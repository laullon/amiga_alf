# Prepared catalog cache in the boot ADF — proposal, 2026-12-10

Historical stage: the [identifier-based automatic cache](identifier-based-adf-cache.md) is now implemented and emulator checked. Its ALZ2 format and no-body-CRC reuse policy supersede the corresponding proposal/baseline below. Measurements below retain their original scope; physical cache qualification remains pending.

Status: proposed in response to the user's idea. A read-only emulator benchmark
is implemented; persistent caching and its format remain unaccepted/unimplemented. The deployed runtime remains the compressed USB loader measured
at 49.76 seconds. This proposal takes priority for evaluation over more assembly
tuning because it can avoid repeating most catalog work on unchanged boots.

## Goal and recommendation

Persist validated, prepared game records in reserved sectors of `ALF/ALF.ADF`.
Compare a small host-generated catalog identifier on boot. Rebuild the cache
only when the source changes, the cache is absent/damaged, or its layout is
incompatible. New cache/state code should use C and normal trackdisk I/O.
Existing assembly need not be removed to prove the new path.

The external catalog remains the source of truth and JSON remains editable.
Even if the library changes daily, later boots that day can reuse the cache.
Do not recompute the source checksum by reading the whole USB catalog on every
boot; doing so would reintroduce the transfer cost the cache is meant to avoid.

## Verified feasibility

- [The image builder](../tools/build_ui.py) produces a raw 901,120-byte ADF,
  with sector-zero loader/identity and a sector-padded HUNK payload starting at
  byte 512. The boot checksum covers the first two sectors. The remaining tail
  is zero-filled, rather than an allocated AmigaDOS filesystem.
- The deployed `ec70957` image has a 27,136-byte padded payload, leaving
  **873,472 bytes / 853 KiB** after byte 27,648. This is measured in the existing
  artifact, not a future permanent reservation or promised executable limit.
- Current explicit prepared records can be serialized in 74 bytes each, without
  pointers: 232,730 bytes for 3,145 games, or 303,104 bytes for the 4,096-game
  maximum. Two maximum bodies plus a 1 KiB header allowance per copy total
  608,256 bytes and fit in the current free tail. Final alignment/reservations
  and metadata have not been assigned; the builder must enforce their bounds.
- Pinned FlashFloppy v3.44
  [`adf_write_track` / `write_batch`](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/image/adf.c)
  validates Amiga sector headers/data and writes sector content into the image
  with `F_lseek`/`F_write`. This confirms source support for writing an ADF, not
  an ALF cache-write hardware pass. The mounted image must be writable and the
  virtual disk must not be write-protected.
- Trackdisk supports sector reads and writes, with `CMD_UPDATE` to flush its
  modified track buffer. Under pre-V36 Kickstart, transfer buffers must be Chip
  RAM. Use bounded Chip scratch and copy to/from the existing public record
  allocation rather than requiring the whole cache to reside in Chip RAM.
  [CMD_READ autodoc](https://d0.se/autodocs/trackdisk.device/CMD_READ),
  [CMD_WRITE autodoc](https://d0.se/autodocs/trackdisk.device/CMD_WRITE),
  [CMD_UPDATE autodoc](https://d0.se/autodocs/trackdisk.device/CMD_UPDATE).

The current boot loader reads only the executable payload. Cache records should
be loaded separately into the existing record allocation; extending the boot
loader's payload length would unnecessarily load cache bytes as executable input
and increase temporary Chip RAM pressure.

## Proposed boot sequence

1. Read bounded cache descriptors from the mounted boot ADF and verify layout,
   lengths, record counts and compatibility. Read only headers at this stage.
2. Enter DA briefly to find the external catalog and read a source identifier
   from its header. The desktop generator computes this from canonical catalog
   content and updates it with every content change. The present ALZ1 header
   has no whole-catalog identifier, so this needs an explicit format decision.
3. If an eligible descriptor has the same source ID, return to the verified
   launcher image and load that cache's prepared records through trackdisk.
   Check cache integrity and record bounds before exposing launchable entries.
4. On mismatch, no eligible cache, or cache read/integrity failure, use the
   existing full DA load, decompression and validation. Retain the source ID
   associated with that accepted load. Then leave DA and verify ALF is mounted.
5. Save successful prepared records to the inactive cache copy, complete and
   verify the write, then publish its descriptor. Show the library even if
   saving fails; an unwritable cache must not invalidate an otherwise valid
   freshly loaded catalog.

A small-header comparison still needs FAT metadata requests and a DA round trip
under the present firmware. It avoids transferring the whole catalog, not all
cylinder-255 activity. Read/check errors are distinct from a positive ID match.
If files change during an update, only commit records tied to the accepted
source version; fail/retry conflicting source identifiers rather than publishing
a mismatched pair. Header/hash scope and generator publication order need a
precise implementation contract.

## Cache representation and consistency

Serialize explicit logical fields with fixed byte order and lengths. Never save
live pointers, OS handles, structure padding, Copper state or other addresses.
The existing 74-byte host experiments supply a useful candidate representation,
but native validation and stream loading remain to be implemented. UI bindings
can be reconstructed cheaply from the accepted logical records.

Each descriptor should identify cache/layout compatibility, source catalog ID,
record count, payload byte length, payload checksum and generation. Protect the
descriptor itself against torn data. Source identity answers whether the library
changed; payload integrity answers whether the cached copy is intact. They are
separate checks. In-memory favourite changes remain outside the catalog cache
unless persistence is separately designed.

Reserve two independent cache areas with descriptors and reject all I/O outside
them. Write the inactive payload first, flush, invalidate the track buffer and
reread to verify, then publish and flush a checked commit descriptor. Keep the
previous committed copy until the new one is accepted. Choose a matching valid
copy rather than trusting a single mutable active-slot flag. Cache reservations
must be outside the loader, executable and boot-checksum-covered sectors; build
checks must reject future payload growth into them.

`CMD_WRITE` can merely dirty the OS track buffer; explicit `CMD_UPDATE` matters.
Trackdisk completion/readback is not by itself a proof of USB controller or
firmware power-loss durability. Validate actual persistence with remount and
power-cycle tests on the Gotek. Two copies reduce interrupted-update risk but
do not provide a general guarantee against physical media/filesystem failure.
Ordinary cache writes should target the mounted ADF through trackdisk, not patch
the USB FAT/image file through raw DA writes.

## Desktop preparation option

The catalog generator could also populate a compatible ADF cache while preparing
the USB. This makes the first boot a cache hit and moves record preparation to
the desktop without changing the bootable program for each collection. It must
preserve the image's versioned code/reserved layout and publish a matched source
ID/cache. Updating an ADF cache is data patching, not recompiling the launcher.

If a future workflow always updates both files together, it could optionally
skip the external ID check and its DA seek. That relies on the preparation
contract: separately replacing the source file would otherwise leave a stale
ADF cache. Keep that behavior distinct from the user's automatic detection
proposal; do not silently adopt it to advertise a faster time.

## Measurements and next proof

Cached data still traverses an emulated floppy, so a 200–300 KiB ordinary disk
read is not instant. Metadata checks, validation/checksum and model/UI setup also
remain. Raw prepared records trade fewer CPU transformations for more disk bytes;
compare against a packed prepared representation only if the initial measurement
justifies the added decoder complexity. No new startup total is predicted.

A first proof should reserve/read an ADF cache with C/trackdisk, compare every
record against the existing parser on KS1.3/1 MB, and measure full cached startup.
Cover empty/max catalogs, incompatible versions, malformed lengths/counts,
truncated/corrupt payloads, and buffer/record-memory placement. Then add the small
source-ID read and cache-hit/miss instrumentation. Test missing/stale/corrupt and
interrupted writes, read-only media and idempotent hits. Preserve current game
launch, disk checks and Load Startup/reset return. Successful physical writes
and persistence need a real-Gotek test with the boot ADF backed up first.

This evaluation wrote documentation only. No new emulator run, runtime change,
USB write, firmware update or starter ZIP rebuild was made. Source inspection,
artifact arithmetic and published device contracts establish feasibility; they
do not yet establish cache performance, durability or implementation correctness.

## Follow-up: maximum-size read benchmark

The user requested benchmarking 4,096 prepared games from the ADF. The
[read-only proof](adf-cache-benchmark.md) now measures 28.797 seconds from splash
setup to first completed menu on KS1.3/1 MB at normal emulated floppy speed.
All records, target bindings, CRC and guards passed. Source-ID checks, cache
writes and automatic refresh remain outside that result. The ordinary workflow
should create/refresh caches automatically; desktop pre-filling remains optional
for advanced users and could patch data into an existing ADF without a compiler.

The subsequent [C optimization](adf-cache-c-optimization.md) reduces that same
maximum-size benchmark to 24.741696 seconds. The record payload, checks and disk
settings are unchanged; the source-ID and persistence limitations still apply.
