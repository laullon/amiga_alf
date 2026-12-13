# Compressed prepared ADF cache — 2026-12-13

Status: implemented; 53 host tests and KS1.3 native load/save/reboot checks pass.
The first physical Gotek F10 result is **25.20 s**, down from 28.96 s raw. See the
[hardware timing and counters](hardware-results/2026-12-13-compressed-adf-timing.md).
The USB catalog stays ALZ2; the prepared ADF cache uses the single current ALFCACH3 layout.

## Controlled full-library result

Both runs use the same 3,145-game genre catalog, program bytes, saved-favourite
snapshot, PAL A500/1 MB profile, local KS1.3 ROM and 100% floppy speed. Only the
ADF cache encoding differs. The benchmark source checks its fixture identifier
without a real Gotek Direct Access transaction. Timings begin at splash setup;
earlier boot loading and the real USB identifier exchange are excluded.

| Work | Raw cache | Desktop-compressed cache |
| --- | ---: | ---: |
| Prepared records | 232,730 bytes | 232,730 bytes |
| Sector-aligned stored body | 232,960 bytes | 112,640 bytes |
| Ordinary ADF reads, including two descriptors | 13.284 s | 6.647 s |
| Decrunch | 0 s | 2.229 s |
| Record validation | 1.846 s | 1.854 s |
| Complete cache load | 15.166 s | 10.870 s |
| Binding and favourites, including their disk reads | 6.200 s | 6.143 s |
| Model initialization and splash teardown | 1.092 s | 1.092 s |
| First menu draw | 0.270 s | 0.272 s |
| **Measured startup** | **23.375 s** | **19.024 s** |

This pair saves **4.351 s / 18.61%**. The disk saving exceeds the added decrunch
cost. Both runs reported identical final free-memory counters and decoded records;
all 3,145 UI-to-launch mappings matched. No whole-cache body CRC ran. See the
[full native evidence](research-results/2026-12-13-compressed-adf-cache.json).

These are one controlled emulator pair, not repeatability statistics. The later
physical F10 pair shows 25.20 s compressed versus 28.96 s raw: a 3.76 s / 13.0%
saving. Its ADF-read phase is 7.40 s and LZ4 decrunch is 2.28 s, with zero observed
transport failures. Real source/drive work is included on hardware and absent
from this emulator fixture. Physical game interaction and automatic C-encoder
refresh/reload remain unconfirmed by those startup photographs.

## Automatic saves and integrity policy

New cache saves use a small portable C LZ4 encoder with one recent candidate per
4,096-entry hash table. The desktop encoder searches more candidates. The Amiga
writer stored this workload in 124,416 bytes, verified every stored byte, committed
bank 1 generation 2 and loaded it correctly in a fresh emulator process. That
reload measured 20.422 s startup. Its different encoder and bank position make it
a persistence/result check, not the primary same-bank timing comparison.

If compression saves no sectors, or save workspace is unavailable, the writer
uses raw storage within ALFCACH3. A compressed read that cannot allocate workspace,
has invalid framing, fails I/O or produces bad records invokes the existing one
bounded source refresh. Normal source imports retain their ALZ2 block checks.

Keep the accepted cache speed policy: source identifier, metadata CRC, decoding
bounds and prepared-record checks; no whole-body CRC on hits. Valid-looking body
corruption can remain undetected. F9 or holding the left mouse button at startup
forces a rebuild from the source catalog. Saved favourites remain independent.

The inactive-bank transaction is unchanged in principle: invalidate and verify
its descriptor, write and flush the body, compare every stored byte, then publish,
flush and verify the committed descriptor. The active bank, program and preference
regions are untouched by a cache save. Encoder workspaces are released on every
success/failure path.

## Format and memory bounds

The existing two descriptor/body locations and 74-byte expanded record layout
remain. Each 512-byte big-endian descriptor contains:

| Offset | Bytes | Value |
| --- | ---: | --- |
| 0 | 8 | `ALFCACH3` |
| 8 | 4 | Version 3 |
| 12 | 4 | Expanded record width, 74 |
| 16 | 4 | Record count, at most 4,096 |
| 20 | 4 | Expanded bytes, count × 74 |
| 24 | 32 | Canonical source identifier |
| 56 | 4 | Nonzero generation |
| 60 | 4 | `CMIT` commit marker |
| 64 | 4 | Physical slot 0 or 1 |
| 68 | 4 | Codec: 0 raw, 1 blocked LZ4 |
| 72 | 4 | Total stored bytes, including sector padding |
| 76 | 4 | Block count: zero for raw, otherwise ceiling(expanded / 16,384) |
| 80 | 38 | Up to 19 big-endian 16-bit payload lengths |
| 118 | 390 | Reserved zero bytes |
| 508 | 4 | CRC32 of bytes 0–507 |

For codec 1, each independent block expands to 16,384 bytes except the tail. A
payload equal to its expanded length contains literal raw bytes; a shorter payload
contains LZ4. The checked directory covers all lengths, with unused entries zero.
Each payload starts on a 512-byte boundary and is padded to that boundary. The
sum of padded payload lengths must equal the stored length and save at least one
sector against raw storage. There are no per-block body CRCs or inter-block
history buffers. Codec 0 has no directory and stores the padded expanded body.

The 68000 loader borrows 16 KiB, reads bounded blocks and decodes directly into
its existing record array. The portable host decoder uses a separate output block
for field conversion. A save temporarily borrows 41,040 bytes for a raw block,
bounded encoded block and 8 KiB hash table; it never places those on the stack.
Source parsing scratch has already been freed before saving. Normal disk reads
retain the existing 11 KiB Chip bounce buffer and ETD media-change checks.

The encoder is C; decompression reuses the already tested 68000 LZ4 decoder.
Compile-time ABI checks still guard the direct 74-byte record mapping. The
header size, block count and all stored/expanded lengths are checked before I/O.
ALFCACH2 is treated as an unsupported saved cache and refreshed from ALFCAT.BIN;
its decoder is not retained. The stable preference format and offsets are unchanged.

## Build and update

The official runtime remains `build/ALF.adf`. A fresh universal image prepares
and compresses its cache on the Amiga after reading the catalog. No per-library
Amiga compilation is needed. An existing ALZ2 ALFCAT.BIN remains compatible.

Optional desktop prefill, including a program upgrade that preserves the current
stick's favourites:

```sh
python3 tools/prepare_adf.py build/ALF.adf build/ALFCAT.BIN \
  build/ALF-ready.ADF --preferences-from build/current-tested.ADF
```

Use a separate output and keep the old tested ADF. The tool validates both
launcher identities/program bounds, copies only the reserved preference regions,
rebuilds the two cache banks and retains the canonical source identifier. Copy the
prepared output as `ALF/ALF.ADF`, verify it and safely eject. If the catalog itself
was edited, use its matching new BIN; no catalog regeneration is needed solely
for this cache update. Whole-ADF hashes change after later saves.

## Verification

Started with an eight-game compressed fixture: native load, save, host verification
of the actual ADF file, and a fresh-process reload all pass. Then ran the controlled
full-catalog raw/compressed pair, full C-encoder save and fresh-process reload.
The ordinary eight-game UI smoke passed raw keyboard/Amiga-key delivery, scrolling
categories, background favourites, F9, copper/scroller animation and screenshot
difference gates. Every loaded full-catalog record was compared with the host
oracle and launch mapping, with record-buffer canaries intact.

Host tests include independent decoding of the C encoder; compressed/mixed/raw
blocks; directory bounds; allocation fallback; malformed LZ4; all interrupted
compressed write/commit positions; source recovery; legacy-cache refresh; unchanged
preference regions; and existing portable policy/UI tests. Sanitizers cover the
C codec, loader and compressed journal tests. No KS2.04 or AROS run was made.

Firmware, game images and the starter release ZIP were not changed. The new
hardware checks are saved-library startup, F10 read/decrunch/validation timings,
existing favourites, one single-disk launch, a multidisk swap and Load Startup
followed by Ctrl–Amiga–Amiga.
