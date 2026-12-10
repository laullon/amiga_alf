# Compressed catalog implementation — 2026-12-10

Historical stage: the [identifier-based automatic cache](identifier-based-adf-cache.md) is now implemented and emulator checked. Its ALZ2 format and no-body-CRC reuse policy supersede the corresponding proposal/baseline below. Measurements below retain their original scope; physical cache qualification remains pending.

Status: implemented and checked on host/native builds. The first compressed
real-Amiga startup reports **49.76 seconds**, down from
[64.46 seconds](scanner-parser-optimization.md#real-amiga-result-6446-seconds).
The two supplied F10 photos show 14 verified blocks, matching input byte counts
and zero recorded transport failures. Game launch/return with this build remains
a separate check.
[ADR 0011](adr/0011-compressed-catalog.md) records the format/backend decision.

## USB and generator

The current launcher reads only root `ALFCAT.BIN`. The manifest JSON remains
the editable source. Generate it with:

```sh
python3 tools/write_catalog.py build/my-games.json build/ALFCAT.BIN
```

The tool retains all game/disk validation and fingerprints, serializes the
internal ALF3 payload and packs independent blocks. Its deterministic Python
compressor has no external package/native-library requirement. It searches a
bounded recent-match chain and selects the smallest of three minimum-match
strategies. Tests independently decode its output with installed liblz4.

The official and emulator builds use the same decoder. The old text filename
is not tried as fallback. Emulator fixtures remain text authoring inputs to
the build tool, which compresses them before embedding them in emulator images.
No fixture or test oracle enters the official ADF.

## ALZ1 byte format

All container integers are big-endian. The fixed 12-byte header is:

| Offset | Bytes | Meaning |
| --- | ---: | --- |
| 0 | 4 | ASCII `ALZ1` |
| 4 | 4 | Expanded byte count, 1 through 524,288 |
| 8 | 2 | Block size, exactly 16,384 |
| 10 | 2 | Block count, exactly ceil(expanded bytes / 16,384) |

Each block has an 8-byte header: raw length (2), packed length (2), and IEEE
CRC-32 of the raw bytes (4), followed immediately by raw-LZ4 bytes. There is
no padding. Raw length must equal the remaining expanded length capped at
16,384; packed length is 1 through 16,464. CRC values match `zlib.crc32`.
The maximum file length is 527,116 bytes, allowing worst-case expansion.
Exact block count, expanded total and file-end consumption are required.

The [LZ4 block specification, v1.10.0](https://github.com/lz4/lz4/blob/v1.10.0/doc/lz4_Block_format.md)
defines tokens, extended lengths, little-endian match offsets and forward
copies from already produced output. Our writer emits its normal final-literal
restrictions. The bounded decoder never depends on spare bytes beyond buffers.
Zero/out-of-range offsets, truncated lengths, missing offsets, overlong copies,
wrong output lengths and absent final literal sequences are rejected.

## Native code and memory

`amiga/src/alf_packed.c` handles streaming headers, exact lengths, validation
and parser delivery. One allocation holds 32,848 bytes of input/output buffers
plus metadata; the full catalog is never expanded in memory. Split ALF3 lines
still use the existing 128-byte parser scratch. Capacity remains 4,096 games.

`amiga/asm/lz4_68000.S` handles bounded block decoding, stream copies and block
CRC. Literals and suitable matches use even-aligned longword moves. Different
parities fall back to bytes; overlapping offsets 1, 2 and 3 copy forwards by
byte so no load consumes not-yet-produced output. Every span is checked before
copying. The internal limits guard all DBRA loops against zero/oversized counts.
Register roles, stack slots and D2–D7/A2–A6 preservation are documented beside
the entries. Interrupts remain enabled; the splash stays animated.

Block CRC uses the existing immutable game CRC table through a new symbol;
the game's C verification algorithm is unchanged. CRC is checked before raw
bytes reach the parser. If a later block fails, the whole catalog is rejected
and earlier partial records are not exposed as launchable games. Streaming
state and scratch are freed on transport, format and remount failures.

## Timings and counters

The exclusive ledger remains nominal PAL VBlank ticks. Schema version 2 has
20 phase and 20 counter entries (696 bytes including the bounded LBA trace).
New rows are LZ4 DECRUNCH and BLOCK CRC32, COMPRESSED INPUT BYTES and VERIFIED
BLOCKS. PARSER INPUT BYTES still means expanded bytes; filesystem consumer
bytes now go to the compressed-byte counter. Framing/copy overhead stays with
the enclosing ownership/remainder bucket. Old photo records remain unchanged.

## Test evidence

All **28 host tests** passed. Coverage includes portable/native parser checks,
CRC/fingerprint regression, codec round trips, overlaps and extended lengths,
odd pointers/canaries, malformed data, chunk boundaries, CRC-before-parser,
capacity overflow, trailing/truncated files and the maximum 512 KiB expanded
container. Independent liblz4 accepted the host compressor's vectors.

ASan/UBSan checks exercised every truncation and one-byte mutation of a valid
container and 10,000 random raw-LZ4 inputs. Native KS1.3 testing used PAL A500,
512 KiB Chip + 512 KiB slow RAM, the full 3,145-game fixture and active splash.
Synthetic vectors cover empty/tiny/incompressible blocks, long lengths, match
offsets 1/2/3/4, four alignment combinations, output canaries, CRCs independent
of the decoder and success/error register/stack gates. No KS2.04 run was made.

The full packed pipeline recovered all 3,145 records with the same populated
record CRC as the frozen parser. Its allocation and the real DMA-sized Chip
buffer fit while records and splash coexist. ID 3,144, selection redraw
33.47 ms, F10 restoration, animation and fresh ordinary boot read after no-DA
failure all passed. These checks do not emulate successful Gotek Direct Access.

The final native 512-byte packed-feed workload took **13,362.240 ms** for
framing/copy, decrunching, block CRC and the current parser. Its exclusive PAL
buckets were approximately **2.52 s decrunch**, **3.52 s CRC**, and **6.90 s
parser**. The report's 10,432.192 ms reference timer measures only the old plain
parser fed already-decoded 16 KiB blocks; it excludes reference decrunching
and is not an end-to-end old/new loading comparison. Allocation, clearing,
record comparison checksums, synthetic corpus and debugger time are excluded
from the packed-workload timer. Diagnostic startup TOTAL includes those extras
and must not be used as USB load time.

A first measured C copy loop added overhead through repeated aliased structure
access. Reusing the bounded assembly literal mover reduced packed-pipeline
time from 14.873 to 13.362 seconds without changing output. Raw artifacts stay
under ignored `build/compressed-catalog-ks13/`.

## Full-library size and deployment

| Item | Value |
| --- | ---: |
| Expanded payload | 224,021 bytes |
| ALZ1 file | 126,977 bytes |
| Size reduction | About 43.3% |
| Blocks | 14 |
| File sectors | 249 instead of 438 |
| Ideal aligned file-only 4 KiB windows | 32 instead of 55 |
| Records | 3,145 |

Metadata windows, file alignment, captures and CPU cost still affect real
loading time. The measured result below includes them; ideal window counts
are not observed transaction counts.

Installed the matching files on UUID `4136CF10-6524-349A-93CC-620E4DF85F29`:

- `ALF/ALF.ADF`: SHA-256 `5ba012acc6449711b717e7be70f006275d2d8800d21577b1b79989336172964c`.
- Root `ALFCAT.BIN`: SHA-256 `31e29114dc5b0d7af2b46a26ed6610cd52be7b310d6f96c33d2f34b372904e4a`.
- Expanded bytes match the prior catalog exactly: SHA-256
  `f52b360d01e14cbe883c1393d24fc89fa5d35ed55df72bc2e650e79033d4b2d4`.

Backed up the old ADF/catalog/configuration locally under
`.local/usb-config-backups/20261210-compressed-catalog-164641/`. The old text
catalog is also preserved on USB under
`FFBACKUP/ALFDEV/20261210-compressed-catalog-164641/ALFCAT.TXT`. The new BIN was
installed before replacing the ADF; text was archived only after both new files
were verified. FF.CFG and both startup files remained byte-identical. Game data
and firmware were not changed. The starter ZIP retains its prior hash and was
not rebuilt. Safe eject succeeded and the mount disappeared. Copy metadata
is in ignored `build/hardware-compressed-catalog/deployment.json`.

## Real-Amiga result: 49.76 seconds

The user's two new F10 photographs show **49.76 seconds / 2,488 PAL ticks**.
The [complete structured record](hardware-results/2026-12-10-compressed-startup.json)
contains all 20 phases and counters. The faint STATUS DECODE row reads 0.96 s;
an original-resolution crop confirms it. All exclusive phases sum exactly.

| Work | Plain catalog / 64.46 s run | Compressed catalog / new run | Time saved |
| --- | ---: | ---: | ---: |
| Status + data capture | 36.92 s | 22.02 s | 14.90 s |
| Status + data scan/decode/CRC/copy | 8.58 s | 5.28 s | 3.30 s |
| Text parser | 7.56 s | 6.84 s | 0.72 s |
| LZ4 decrunch | 0.00 s | 2.46 s | -2.46 s |
| Block CRC-32 | 0.00 s | 3.58 s | -3.58 s |
| Other phases | 11.40 s | 9.58 s | 1.82 s |
| **Total** | **64.46 s** | **49.76 s** | **14.70 s** |

This is **22.8% less elapsed time**. Reduced captures and decode work account
for most of the gain; the new decrunch/CRC phases cost 6.04 seconds. Parser
input remains identical. The 0.72 s parser difference is one measured workload
result, not a new parser implementation or a promised repeatable saving.

| Counter | Previous | New |
| --- | ---: | ---: |
| File sectors | 438 | 249 |
| FAT sectors | 6 | 3 |
| Total sector requests | 448 | 256 |
| SET_LBA commands / cache misses | 64 | 38 |
| Capture-cache hits | 384 | 218 |
| Status captures | 65 | 39 |
| Fresh data captures | 64 | 38 |
| Total captures | 129 | 77 |
| Parser input bytes | 224,021 | 224,021 |
| Compressed input bytes | Not applicable | 126,977 |
| Verified blocks | Not applicable | 14 |
| DMA timeouts / ACK retries / decode failures | 0 / 0 / 0 | 0 / 0 / 0 |

Request reconciliation is 1 MBR + 1 BPB + 2 root + 3 FAT + 249 file = 256.
Cache hits plus misses are 218 + 38 = 256. There are exactly 38 commands and
38 fresh data captures; 39 status captures include the initial probe. The
1.52-second ACK settle equals 38 commands times two PAL frames. Both seeks
still count 255 pulses. File sectors equal ceil(126,977 / 512).

Captures remain **22.02 s / 44.3%** of total. MFM decode, parsing, decrunch
and block CRC consume another 18.16 s; all other phases consume 9.58 s. There
is no missing ledger time or recorded retry storm. This does not isolate USB
bulk speed: captures include the emulated floppy bitstream and synchronization.
Decrunch/CRC costs are close to their prior native 2.52/3.52-second measurements.

This is one reported startup, not repeatability or broad compatibility evidence.
The hashes above are attributed from the preceding verified deployment; photos
do not display them. The physical ROM/RAM configuration, menu count, game launch,
disk swaps and return behavior are not established by these screens. Original
photos and their metadata stay local. The [follow-up analysis](compression-followup-analysis.md)
ranks remaining work and separates host-only size experiments from hardware facts.

## Real-Amiga test and rollback

1. On a further run, confirm the full library opens with 3,145 games.
2. Before Play, capture both F10 pages and compare against this 49.76-second run.
3. Expect 224,021 PARSER INPUT BYTES, 126,977 COMPRESSED INPUT BYTES, 14 VERIFIED
   BLOCKS and zero transport failures. Record actual window/capture counts and
   the new decrunch/CRC phases; metadata/alignment prevent assuming a fixed total.
4. Return to the menu, launch a familiar game, and confirm Load Startup plus
   Ctrl–Amiga–Amiga return.

Rollback restores the backed-up old `ALF/ALF.ADF` and root `ALFCAT.TXT` together.
The old loader uses TXT; the new loader uses BIN. Keep matched pairs. Existing
starter archives retain their own older matched files until a requested release.
