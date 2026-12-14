# Automatic ADF catalog cache — 2026-12-10

Current encoding: [ALFCACH3 compressed prepared records](compressed-adf-cache.md),
added 2026-12-13. The original timing experiments below used the raw ALFCACH2
cache. Source-ID freshness and the accepted integrity policy remain unchanged.

Later UI work adds [independent saved favourites and scrolling genres](favourites-and-categories.md). The benchmark below describes its original cache-only revision; it does not include subsequent settings startup work.

Status: integrated in the official launcher; host and KS1.3 emulator checks pass.
These were the checks at the time of this experiment. Later [physical startup measurements](hardware-results/2026-12-13-compressed-adf-timing.md) cover the compressed cache.
[ADR 0012](adr/0012-identifier-based-adf-cache.md) records the accepted speed policy.

## User behavior

ALF keeps the prepared game list inside `ALF/ALF.ADF`. On first boot it reads and
validates root `ALFCAT.BIN`, prepares the records, and saves them automatically.
Later boots read the small source identifier and reuse those prepared records
while the catalog is unchanged. Editing the JSON and regenerating `ALFCAT.BIN`
changes its identifier and triggers a full refresh on the next boot. Compiling
a separate launcher for each collection is unnecessary.

Press **F9** in the library, including the catalog error screen, to force a
full reread and rebuild. Alternatively hold the **left mouse button** while
ALF starts. Both work from the source catalog. The later [saved-favourites implementation](favourites-and-categories.md) keeps user star overrides through these rebuilds.
They do not change game disk contents. F10 startup titles distinguish SAVED
LIBRARY, CACHE SAVED and CACHE NOT SAVED. A failed save still permits browsing
and launching the successfully validated in-memory list.

The ADF must be writable: neither FlashFloppy's write protection nor the FAT
read-only attribute may prevent its update. Keep a backup. Replacing the ADF
with a fresh build discards its cache; ALF recreates it. The entire ADF hash
naturally changes after a successful save. Firmware is unchanged by caching.

## Accepted validation policy

A catalog identifier is a source freshness label. The host computes SHA-256
once over canonical ALF3 bytes. The Amiga compares those 32 bytes; it does not
rehash the source or the entire prepared cache on hits. Only the small source
header and cache descriptors have metadata CRCs on that path.

Count, version, byte length, fixed string bounds, padding and scalar checks
remain. Detected bad cache records/read failures cause one full-source retry.
A printable body alteration that still satisfies those checks can be accepted.
That is intentional: the cache is rebuildable, and normal boots favor speed.
F9 is the recovery route for an apparently wrong list. It is not a security or
cryptographic integrity guarantee. Fresh source imports still check all LZ4
block CRCs; MFM CRC16 and mounted-game fingerprints are unchanged.

## Current USB container: ALZ2

Only root `ALFCAT.BIN` in the current ALZ2 container is accepted. Generate it
with the ordinary Python catalog tool. Upgrade the launcher and regenerate the
catalog as a pair; ALZ1 from the preceding implementation is not compatible.
JSON authoring, ALF3 records, independent 16 KiB raw LZ4 blocks, block headers
and the 512 KiB expanded limit remain as described in the
[compression report](compressed-catalog.md). ALZ2 replaces its 12-byte header
with this 64-byte header; integers below are big-endian.

| Offset | Bytes | Value |
| --- | ---: | --- |
| 0 | 4 | `ALZ2` |
| 4 | 4 | Expanded ALF3 byte count |
| 8 | 2 | Block size, 16,384 |
| 10 | 2 | Block count, ceiling(expanded bytes / 16,384) |
| 12 | 32 | SHA-256 of canonical expanded ALF3 bytes, generated on host |
| 44 | 16 | Reserved zero bytes |
| 60 | 4 | CRC32 of bytes 0–59 |

`alf_packed_identify` checks this bounded prefix before decoding. A matching
cache returns a successful prefix-stop to the FAT reader without walking the
remaining file chain. A mismatch continues into the existing checked stream
in the same DA transaction. The 8-sector transport capture may contain more
than the requested header sector; it is not a claim of a 64-byte wire transfer.
The existing verified remount/seek back to the launcher still happens.

The local 3,145-game source remains 224,021 expanded bytes and the packed file
is now 127,029 bytes: 52 header bytes more than ALZ1. This is a format change,
not a different game selection or new compression algorithm.

## Reserved ADF layout

The builder requires boot plus padded executable to end by byte 67,584.
It rejects larger official images instead of overlapping cache metadata.
The normal 880 KiB image contains no cache initially. Descriptor locations are
on different tracks, and data banks are separated from the program and each
other. All offsets are absolute ADF bytes.

| Region | Offset | Capacity |
| --- | ---: | ---: |
| Boot and program | 0 | Must end by 67,584 |
| Descriptor 0 | 67,584 | 512 bytes |
| Descriptor 1 | 73,216 | 512 bytes |
| Record bank 0 | 270,336 | 303,104 bytes (4,096 × 74) |
| Record bank 1 | 574,464 | 303,104 bytes (4,096 × 74) |
| ADF end | 901,120 | Last bank ends at 877,568 |

Each expanded record is explicit big-endian data: title 24 bytes, folder 9, image 13,
boot CRC32 4, sample CRC32 4, sample sector 2, disk count 1, genre 10, year 5,
category 1 and initial favourite 1. String tails are zero-filled. Compile-time
68000 ABI checks permit direct reads into the allocated record array; portable
host tests use a field codec. Partial final sectors never overwrite the array.

The current ALFCACH3 descriptor contains:

| Offset | Bytes | Value |
| --- | ---: | --- |
| 0 | 8 | `ALFCACH3` |
| 8 | 4 | Layout version 3 |
| 12 | 4 | Record size 74 |
| 16 | 4 | Record count, 0–4,096 |
| 20 | 4 | Body length, count × 74 |
| 24 | 32 | Source catalog identifier |
| 56 | 4 | Nonzero generation, serial comparison with wrap |
| 60 | 4 | Commit marker `CMIT` |
| 64 | 4 | Physical slot 0 or 1 |
| 68 | 4 | Codec: raw 0 or blocked LZ4 1 |
| 72 | 4 | Stored bytes including sector padding |
| 76 | 4 | Block count, zero for raw |
| 80 | 38 | Up to 19 16-bit payload lengths |
| 118 | 390 | Reserved zero bytes |
| 508 | 4 | CRC32 of descriptor bytes 0–507 |

Independent compressed blocks expand to at most 16 KiB, directly into the native
record array. The [compression guide](compressed-adf-cache.md#format-and-memory-bounds)
defines literal blocks, padding and directory bounds. There is no body CRC in the descriptor. Match the source ID and choose the
newest compatible committed descriptor. Incompatible, empty, torn or unreadable
metadata is ignored. A failed body load triggers the bounded source refresh;
it does not publish partially loaded records to the UI.

## Save transaction and disk ownership

`amiga/src/alf_catalog_cache.c` owns the portable policy. A refresh selects the
inactive slot, writes a zero descriptor, flushes/invalidates and verifies it.
It then writes the padded body, flushes/invalidates and reads back every byte
for comparison. Only then does it write, flush and verify the committed
descriptor. The prior committed bank remains untouched. Read-only or failed
saves produce CACHE NOT SAVED, preserving the valid in-memory library.

`amiga/flashfloppy/cache_disk.c` uses its own synchronous IOExtTD request and
an 11 KiB Chip buffer where required by KS1.3. Chip-resident record arrays can
be read directly. ETD operations pin transactions to the device change count.
After raw DA's independently verified launcher remount, the adapter refreshes
that token. Before the first write it checks the launcher identity and payload
boundary. Writes are limited to the two descriptor sectors and record banks.
No raw USB FAT writes are introduced.

Trackdisk writes can be buffered; the implementation flushes and invalidates
before readback. See [CMD_WRITE](https://d0.se/autodocs/trackdisk.device/CMD_WRITE)
and [CMD_UPDATE](https://d0.se/autodocs/trackdisk.device/CMD_UPDATE). The pinned
FlashFloppy v3.44 [ADF writer](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/image/adf.c)
supports image writes. These sources establish the intended interfaces, not
physical power-loss durability of this new ALF path. Two-bank sequencing and
host interruption tests do not establish atomicity across arbitrary USB/FAT
failure or power loss.

## Measured cache-hit segment

The [structured evidence](research-results/2026-12-10-identifier-cache.json)
contains reports, source/artifact hashes and test boundaries. The same 4,096
synthetic records occupy 303,104 bytes, with host-observed body CRC `21984c03`.
The benchmark now runs the same cache controller and trackdisk adapter as the
official launcher. Its source callback supplies only the fixture ID; successful
Gotek DA cannot be modeled by ordinary floppy emulation.

Three final cold boots on cycle-exact PAL 68000, KS1.3, 512 KiB Chip plus 512 KiB
slow RAM, and 100% floppy speed each measured **20.675776 seconds** from splash
setup to completed menu. The prepared array remains in Chip RAM, with production
target arrays and transport code retained. There were 29 reads / 304,128 bytes,
including both descriptors. No whole-body CRC ran in the guest. The host later
dumped and compared every loaded byte with the independent fixture.

| Work | Previous strict CRC benchmark | Identifier-based cache |
| --- | ---: | ---: |
| Trackdisk reads | 16.308992 s | 16.960384 s |
| Whole-body CRC | 4.473024 s | 0 s |
| Record validation | 2.392320 s | 2.398592 s |
| Total splash-to-menu | 24.741696 s | 20.675776 s |

The change saves **4.065920 seconds / 16.4%** against the optimized strict-CRC
benchmark, or 8.121344 seconds against the original 28.797120-second proof.
The new image reads both descriptors and uses the new layout, so I/O timing
is not byte-for-byte identical to the older benchmark. Selection redraw was
31.296 ms with 4,096 entries; all target bindings and last ID 4,095 passed.

The write test resumed after normal UI checks, saved all 4,096 records into
slot 1/generation 2, and read them back. Host inspection confirmed that only
that descriptor and body changed: boot/program bytes and the prior bank stayed
identical. A separate emulator process then booted the written ADF, chose slot
1/generation 2 and reached the menu in **20.775616 seconds**, with the same exact
body and no guest body CRC. The small timing difference is not a hardware
variance estimate. FS-UAE used writable images only on a disposable copy;
see its [writable-image option](https://fs-uae.net/docs/options/writable_floppy_images/).

These times exclude initial ROM/program/screen/font startup, the real DA/FAT
source-ID query and all save/refresh work. The native write test is not a timed
physical refresh. Do not compare this maximum-size synthetic cache workload
directly with the 3,145-game physical compressed load of 49.76 seconds.

## Validation and reproduction

All 37 host tests pass, including ASan/UBSan cache-policy checks: hit, changed
ID, forced rebuild, record corruption, failed reads, empty/maximum counts,
read-only media, interrupted writes, dropped invalidation and generation wrap.
The selected policy is tested explicitly: sane printable body corruption is
accepted until forced rebuild; malformed bounds/padding trigger full refresh.
The FAT prefix-stop test succeeds without reading a deliberately broken tail.

The native benchmark checks 1,123 independent CRC/validator cases after timing,
canaries and all records/targets. The ordinary UI fixture passes F9 reload and
exact frame restoration. The separate 3,145-game probe passes full ALZ2 decoding,
record comparison, native MFM/ABI checks, both F10 pages and expected no-DA error
handling. No KS2.04 or AROS run was made.

```sh
python3 -m unittest discover -s tests -v
python3 tools/build_ui.py
python3 tools/build_ui.py --emulator --smoke
python3 tools/smoke_ui.py --output build/cache-ui-ks13
python3 tools/build_ui.py --emulator --smoke --adf-cache-benchmark
python3 tools/smoke_ui.py --adf-cache-benchmark --output build/cache-hit-ks13
python3 tools/smoke_ui.py --adf-cache-benchmark --adf-cache-write-test --output build/cache-write-ks13
python3 tools/smoke_ui.py --adf-cache-benchmark --image build/cache-write-ks13/writable-cache.adf --output build/cache-written-cold-ks13
```

The developer benchmark seeds its fixture into an ADF; normal installation does
not require that tool. Smoke images with embedded full-library diagnostic data
may exceed the official reserved-program boundary; they are read-only fixtures
and never enter the persistent writer.

## Next physical test

Install a matched current ADF and regenerated ALZ2 catalog, keeping a backup.
Observe the first full refresh and CACHE SAVED result, then record F10 on a
second boot showing SAVED LIBRARY. Confirm the game count, navigation, a single
and multidisk launch, and return. Change one catalog entry on the computer and
confirm one refresh followed by reuse; also try F9 and a write-protected copy.
Do not deliberately interrupt writes on the only copy of a library. Physical
persistence, complete timing and game launch/return remain open until reported.

## Optional desktop prefill

Advanced users can prepare the same universal ADF with a verified catalog using
Python only. This does not require the Amiga compiler and is optional; automatic
first-boot caching remains the normal installation path.

```sh
python3 tools/prepare_adf.py build/ALF.adf build/ALFCAT.BIN build/ALF-ready.adf
```

Keep the input ADF and catalog. Install the output as `ALF/ALF.ADF` alongside the
same root `ALFCAT.BIN`. The tool verifies ALZ2 block CRCs and the source identifier,
serializes the prepared records in explicit 68000 byte order, clears both old
catalog banks and commits bank zero. It checks launcher identity/checksum and the
reserved program boundary. Only reserved catalog bytes change; any independent
favourite pages already present in the input ADF are preserved. A fresh official
ADF has no saved user favourites. This tool does not merge preferences from a
different ADF. The existing F9 recovery path and future catalog refreshes work
normally. The CLI writes a separate output so the input remains a backup.

Host differential tests compare all 4,096 prepared records with the production C
parser and load the resulting image through the production C cache loader. The
full real library can be prepared on the host without running a large emulator
fixture. First hardware reuse of this prefilled image remains a separate check.

For a program upgrade that preserves the stick's latest favourite choices, use
`--preferences-from build/current-tested.ADF` with `prepare_adf.py`. Only the
stable reserved preference regions are copied from that donor; its old program
and cache descriptors/bodies are not reused. Keep the donor as a backup. Existing
ALZ2 source catalogs stay compatible with the new cache runtime. Unsupported
older saved caches refresh from that source automatically.
