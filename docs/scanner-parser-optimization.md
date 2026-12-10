# Completed MFM scanner and parser optimization — 2026-12-10

Status: native checks passed, and the real-Amiga startup report now measures
64.46 seconds with unchanged counters and zero recorded transport failures.
Game launch/return for this image remains unconfirmed. Compare against the previous [79.24-second hardware ledger](mfm-timing-results.md#first-real-amiga-catalog-result).

## MFM scanner

`amiga/asm/mfm_68000.S` now finds syncs, checks the complete ID, validates its
CRC and bounds the following data field. It keeps the original cylinder 255,
head zero, requested sector, size code 2, maximum 64-word ID/data separation,
three-sync recognition and overlap/rejection rules. Raw clock bits are masked
for payload/header comparisons as before.

The fast word loop uses DBEQ chunks of at most 65,536 eligible words, retaining
a full 32-bit remainder. No candidate read crosses the supplied word count.
A native test places a valid field beyond word 65,536 to check chunk rollover.
The internal finder returns the FB pointer and mark+1 retry offset. C retains
status interpretation, output acceptance, cursor fallback and transport
orchestration. A failed data CRC/status check starts a new search without
carrying the rejected field's ID into it. Successful public cursors still
advance past the complete data field and are invalidated on every capture or
command overwrite.

Register roles, stack slots, bounds and failure contracts are documented at
the entry point. The existing fused data decoder and command encoder retain
their behavior. STEP pacing, motor/ACK waits, post-ACK fresh capture and game
fingerprint verification were not changed.

## ALF3 parser

The parser consumes complete input lines directly and copies only a line split
across input blocks into its 128-byte scratch area. It retains no pointers into
the caller's block after `feed()` returns. Copy and character validation now
share one field pass; a separate tokenization pass was discarded after native
measurement showed a modest saving.

`amiga/asm/catalog_68000.S` provides bounded newline search, field copy/check,
decimal conversion and CRC-text conversion. C retains ALF3 grammar, record
state, capacity/error handling and metadata assignment. Full-width internal
scalar arguments avoid narrow-argument ABI ambiguity. Helpers preserve
D2–D7/A2–A6, use byte loads/stores for strings, and advance a cursor only after
success. CRC text `FFFFFFFF` remains a valid value, separate from the boolean
success return. Decimal bounds prevent overflow while retaining leading zeroes.

Two immutable ASCII tables total 512 bytes. The parser translation unit uses
O2 on the 68000; other C files retain Os. All normal HUNK and allocation checks
still apply. Host builds use portable helper equivalents. The official and
emulator builds both use the same assembly backend, with no user-facing
backend/format variants. ALF3, CRLF handling, empty years, final records without
LF, capacity limits and invalid-input behavior remain compatible.

## Validation and measurements

All **23 host tests** passed. The added differential corpus compares the new
portable parser with a frozen copy from `35a5d2e`, including 24,576 mutated
inputs plus chunk-size/capacity cases. The same corpus passed AddressSanitizer
and UndefinedBehaviorSanitizer. Existing FAT, parser-boundary, MFM golden,
image-packing and UI-model checks remain in the suite.

Native KS1.3 testing used the PAL A500 profile with 512 KiB Chip + 512 KiB slow
RAM, Copper Dreams active and the exact 224,021-byte, 3,145-game catalog. No
KS2.04 test was run for this change, following the user's instruction.

- MFM comparisons cover rotations, truncations, corrupt/later copies, every
  ID component/CRC, odd output addresses, buffer canaries, invalid arguments,
  wide scan counts and register/stack preservation.
- Native parser checks include 256 mutated/truncated records, output canaries
  and success/error ABI checks for each new helper. The complete old and new
  parsers then use the same record array, clearing it between runs. Matching
  CRCs over all populated records verify identical contents, including equally
  initialized tails/padding, without allocating a second 300 KiB array.
- Parser timing covers begin, sector-sized feed calls and finish. Allocation,
  clearing, comparison CRCs and debugger output are excluded. Both runs use
  the same 512-byte chunks and have the splash active.

| Parser workload | Before | After |
| --- | ---: | ---: |
| Full 3,145-record catalog | 10,465.408 ms | 7,075.136 ms |

This is about 32% less parser time. The 79.24-second hardware run's parser was
10.66 seconds; it is a separate measurement, not this native benchmark.

| MFM workload, splash active | Earlier kernel + C scanner | Completed assembly scanner |
| --- | ---: | ---: |
| Early-position status | 19.456 ms | 16.192 ms |
| Eight sectors, scan restart per request | 512.320 ms | 219.456 ms |
| Eight sectors, advancing cursor | 162.112 ms | 122.304 ms |

The earlier numbers are retained from `build/mfm-full-ks13/`; the same
synthetic vector generator is used by `build/scanner-parser-ks13/`. Interrupt
phase and code placement vary, and hardware status location is not reproduced
by an early-position synthetic sector. These are CPU comparisons, not promised
total hardware savings. Command encoding is unchanged (about 10.82 ms active,
9.86 ms idle in the final run); its earlier provisional 10 ms active goal is
still narrowly missed.

The full native UI reached ID 3,144, selection redraw took 33.34 ms, the splash
animated and the concurrent catalog/splash/DMA allocation passed. F10 pages
restored the menu exactly; the negative DA path reread the ordinary boot ADF.
The official image has 3 valid hunks, 185,264 allocated hunk bytes and a
25,404-byte executable. Test references/corpora are excluded from it. Raw
reports remain private under ignored `build/scanner-parser-ks13/`.

## Hardware deployment

Replaced only `ALF/ALF.ADF` on UUID `4136CF10-6524-349A-93CC-620E4DF85F29`,
rereading the copied bytes. Image SHA-256:
`42aaec8b63e2cb2561ca3312b6c2af9450eb7159c64ba3af1f78f38ab101abd6`.

The previous 79.24-second image and catalog/configuration were backed up under
`.local/usb-config-backups/20261210-scanner-parser-160509/`. The 224,021-byte,
3,145-game root catalog still hashes to
`f52b360d01e14cbe883c1393d24fc89fa5d35ed55df72bc2e650e79033d4b2d4`.
FF.CFG and both startup files remained byte-identical. Game data and firmware
were not changed. The starter ZIP was not rebuilt. Safe eject of disk16
succeeded, and the USB mount disappeared. Local copy metadata is retained in
`build/hardware-scanner-parser/deployment.json`.

1. Cold boot with the USB in the Gotek and confirm the full library opens.
2. Before Play, capture both F10 pages. Compare TOTAL 79.24, STATUS DECODE 4.92,
   DATA DECODE 15.22 and PARSER 10.66 seconds from the previous image.
3. Check transport errors remain zero. The same catalog previously used 448
   requests, 64 LBA selections, 65 status captures and 64 data captures.
4. Return to the library, launch a familiar game, and test Load Startup plus
   Ctrl–Amiga–Amiga return.

The approximately 37 seconds of physical captures in the previous run remain
a separate cost. This change does not implement compression or shorten a
capture. The resulting hardware ledger is recorded below.

## Real-Amiga result: 64.46 seconds

The user supplied the timing and counter photos after testing this image.
Converted local HEIC previews and magnified the numeric column for transcription;
the originals and EXIF metadata remain local. The structured
[hardware record](hardware-results/2026-12-10-scanner-parser-startup.json)
contains all phases, counters and evidence filenames.

| Exclusive phase | Previous hardware run | New hardware run |
| --- | ---: | ---: |
| Other / remainder | 0.00 s | 0.00 s |
| Splash setup | 0.64 s | 0.64 s |
| Fresh boot read | 0.30 s | 0.30 s |
| Disk ownership | 0.26 s | 0.26 s |
| Motor wait | 0.64 s | 0.64 s |
| Seek to 255 | 1.38 s | 1.34 s |
| Command encode | 0.84 s | 0.74 s |
| Command DMA | 2.26 s | 2.22 s |
| ACK settle | 2.56 s | 2.56 s |
| Status capture | 18.30 s | 18.30 s |
| Status decode | 4.92 s | 1.40 s |
| Data capture | 18.60 s | 18.62 s |
| Data decode | 15.22 s | 7.18 s |
| Parser | 10.66 s | 7.56 s |
| Seek to zero | 1.34 s | 1.36 s |
| Restore / verify | 0.78 s | 0.80 s |
| Model / splash end | 0.30 s | 0.30 s |
| First menu draw | 0.24 s | 0.24 s |
| **Total** | **79.24 s** | **64.46 s** |

Every phase sums exactly to the displayed total, 3,223 PAL ticks. All counters
are identical to the previous run: 1 MBR, 1 BPB, 2 root, 6 FAT and 438 file
reads (448 total); 64 SET_LBA attempts/command starts; 384 capture-cache hits
and 64 misses; 65 status captures and 64 data captures; 255 steps each way;
224,021 parser-input bytes. DMA timeouts, ACK retries and decode failures are
all zero. Counter sums, file-sector rounding and the two-frame ACK settle
also reconcile exactly.

The 14.78-second reduction is about 18.7%. Scan/decode phases save 11.56 s
and parsing saves 3.10 s: together they explain 14.66 s of the total change.
Captures differ by only 0.02 s, and the other phases improve by 0.14 s. This
supports the intended CPU improvements on the same recorded workload rather
than an explanation based on fewer transfers or avoided retries. Individual
quantized phases and run-to-run variation still limit finer attribution.

Capturing now consumes 36.92 s, about 57.3% of the total. Scan/decode is 8.58 s,
parsing 7.56 s, and other phases 11.40 s. The next large candidate is reducing
transferred catalog data, with a separately measured fast decrunch path.
Compression is still unimplemented in the official loader; no lower load-time
promise follows from the earlier isolated compression experiments.

These photos establish a startup/transport result, not a complete hardware
qualification. Build/catalog hashes are attributed from the immediately
preceding verified deployment; hashes, physical Kickstart/RAM layout, menu
count and game-launch/return behavior are not independently visible in the
two report pages. No runtime, USB or firmware changes or additional emulator
runs were made while recording this evidence. The starter ZIP is unchanged.
