# MFM assembler and loading counters — 2026-12-10

Status: native KS1.3 checks passed; the first real-Amiga catalog measurement
reports 79.24 seconds and no recorded transport errors. Game launch and return
for this image remain unconfirmed. The user requested hardware testing instead
of further KS2.04 runs. See the hardware result below.

## First implementation — 5ac4ff9

That first build uses `ALF_MFM_68000` and
[`mfm_68000.S`](../amiga/asm/mfm_68000.S). The bounded sync/ID scanner and
seven-byte ID CRC stay in C. Two plain-68000 kernels handle the expensive work:

- Decode the 515-word data field once, update CRC-16 and copy its 512 payload
  bytes in the same pass. CRC includes the mark, both received CRC bytes and
  the three preceding A1 sync bytes. A zero residual is required.
- Encode the entire 535-word command with continuous previous-data-bit state,
  named-sector mark, syncs, CRC and gaps. Separate high/low CRC tables avoid
  two eight-bit shifts per byte in this loop.

Generated lookup tables occupy 1,792 bytes and can be verified with
`python3 tools/generate_mfm_tables.py --check`. Register roles, C stack offsets,
clobbers, alignment, output bounds and failure contracts are documented beside
the entry points. Callee-saved registers are saved once per kernel invocation.

`alf_mfm_sector_next()` advances a validated offset through an immutable raw
capture. An out-of-order request may fall back to the beginning. Every command
write and fresh DMA invalidates that cursor. No fields are stitched across a
capture boundary; a complete later copy is required. Failed output bytes are
unspecified and never supplied to the parser.

The controller handoff, STEP delay, motor waits, acknowledgement checks,
post-ACK fresh capture and mounted-game fingerprints retain their existing
behavior. There is no new catalog format, compression or firmware change.
Portable C is retained for host checks and as a test-only native oracle; the
shipping ADF links one backend.

## Timing ledger and F10 report

`alf_profile.c` records exclusive elapsed PAL VBlank ticks with 20 ms nominal
resolution. No CIA timer is borrowed and no beam timestamp controls a drive
wait. A scope charges elapsed ticks to the current bucket and returns its
parent; nested work is not counted twice. OTHER / REMAINDER accounts for all
unclassified work. The exact integer sum equals TOTAL, including tick rollover.
An individual short operation can read zero; aggregate phases are the useful
hardware measurement. Interrupt work and scheduler waits are included.

Startup observation begins immediately before splash setup and ends after the
first menu draw and `WaitBlit()`. Boot loading before the splash is excluded.
The last launch attempt replaces this report: it measures transport and media
verification, excluding the ready text and intentional 60-frame reboot delay.
Successful launches leave the launcher, so capture startup data before Play.

Press **F10** for timings, **F10** again for counters, and **F10** or **Escape**
to return to the menu. A click also closes the report. Navigation and joystick
launches are suppressed while the report is open. Reports are available after
a catalog error as well as a successful load. They stay in RAM.

The phases distinguish splash setup, fresh boot read, disk ownership, motor
wait, both seeks, command encoding/DMA, ACK settle, status capture/decode,
data capture/decode, parser, restore/verify, model setup and first drawing.
DISK OWNERSHIP includes unscoped control/FAT orchestration while the raw disk
resource is held, as well as acquisition/handoff; it is not solely lock wait.
Counters distinguish MBR/superfloppy, partition BPB, root, FAT and file requests;
SET_LBA attempts; raw-capture cache hits/misses; status/data captures; DMA
timeouts; ACK retries; decode failures; commands started; seek pulses; parser
bytes. DECODE FAILURES includes missing/truncated/invalid fields and CRC or
status rejection; it does not claim to isolate CRC failures.

The fixed report occupies 680 bytes, including the first 128 logical USB LBAs
and a dropped-trace count. Full request/transaction totals continue after the
trace fills. No per-byte logging, unbounded allocations or USB logging writes
are introduced. Memory is independent of catalog size.

## Native validation and measurements

The final full-catalog run used FS-UAE 3.2.35, PAL A500, 512 KiB Chip + 512 KiB
slow RAM, local Kickstart 1.3 and the exact 224,021-byte, 3,145-game catalog.
The 8,192-word input buffer is in Chip RAM. Independent Python/binascii vectors
contain status plus eight data sectors, repeated over a rotational track.

Checks cover eight rotational starts; complete later copies after corruption;
truncated data and missing IDs; null/short arguments; odd payload addresses;
buffer canaries; sixteen deterministic random command payloads compared word
for word; full-width return values; D2–D7/A2–A6 preservation and stack balance
on success/error. Fine diagnostic beam reads use separate stable word samples;
monotonicity is checked across multiple frame/beam rollovers. The production
ledger uses only VBlank ticks.

| Work | C reference, splash active | Assembly, splash active | C reference, splash ended | Assembly, splash ended |
| --- | ---: | ---: | ---: | ---: |
| Status decode | 100.928 ms | 19.456 ms | 84.864 ms | 14.976 ms |
| Eight sectors, restart scan each time | 1,177.984 ms | 512.320 ms | 1,012.608 ms | 443.136 ms |
| Eight sectors, advancing cursor | — | 162.112 ms | — | 131.968 ms |
| Command encoding | 174.656 ms | 11.008 ms | 150.208 ms | 9.856 ms |

Command figures average eight encodes to reduce interrupt-phase noise. Other
figures measure one complete workload; PAL scanlines convert at 0.064 ms.
These are like-for-like current fixtures, so their C numbers need not equal
older synthetic fixtures. The 200 ms decode goal passes. The provisional
10 ms encoder goal is narrowly missed with animation; correctness checks were
retained and the miss is recorded rather than hidden by rounding.

The full catalog reached ID 3,144, selection redraw took 33.47 ms, the splash
and scroller animated, and concurrent catalog/splash/DMA allocation passed.
F10 pages restored the original menu pixels. Both startup and negative-launch
ledgers reconciled exactly. The ordinary boot ADF remained freshly readable
after the expected no-DA failure. All 22 host tests passed, including timer
rollover/nesting/trace bounds and FAT request-purpose counts.

An earlier eight-game run also passed on KS2.04 before the user's instruction
to stop further tests. It is not final full-catalog KS2.04 qualification.
The final full-catalog KS1.3 run completed while the remaining test sequence
was being cancelled. No maximum-catalog rerun is claimed for this change.
Native smoke totals include fixture waits and diagnostic workloads; they are
not predictions of hardware startup time. Raw artifacts remain under ignored
`build/mfm-full-ks13/`.

## Hardware deployment and requested test

Copied and reread the official image at `ALF/ALF.ADF` on UUID
`4136CF10-6524-349A-93CC-620E4DF85F29`, then safely ejected `disk16` and verified
the mount disappeared. Image SHA-256:
`f9a0703dfc8ca3de21f2ba292466133ab5b2ab94a3332cc119d79c086c7d9974`.
The previous image and configuration are backed up locally under
`.local/usb-config-backups/20261210-mfm-counters-151847/`.

The root catalog remains 224,021 bytes / 3,145 games, SHA-256
`f52b360d01e14cbe883c1393d24fc89fa5d35ed55df72bc2e650e79033d4b2d4`.
The startup/current-image files and `FF.CFG` remain byte-identical. Game data
and firmware were not changed. The starter ZIP was not rebuilt.

1. Plug the USB into the Gotek and cold boot the Amiga.
2. Time from splash appearance to the complete library; confirm 3,145 games.
3. Before launching anything, capture both F10 report pages and their TOTAL.
4. Return to the menu and launch a familiar single-disk game; note its delay.
5. Use Gotek Load Startup, then Ctrl–Amiga–Amiga, and confirm the menu returns.

The steps above were the deployment instructions; the resulting startup
photos are transcribed below. Game-launch/return confirmation remains open.
The separate [assessment of the supplied review](code-review-assessment-2026-12-10.md)
explains why cost rankings and additional caches need this evidence.

## First real-Amiga catalog result

The user supplied the two F10 startup pages on 2026-12-10. All 18 phase values
were transcribed from the photo, with a magnified view used to distinguish
faint digits. Their sum is exactly **79.24 seconds**, or 3,962 PAL ticks.
The structured [hardware record](hardware-results/2026-12-10-library-startup.json)
contains every phase/counter and source-photo filename. Original photos remain
local; no original photographs, EXIF data, ROMs or game data were added to Git.

| Exclusive phase | Seconds |
| --- | ---: |
| Other / remainder | 0.00 |
| Splash setup | 0.64 |
| Fresh boot read | 0.30 |
| Disk ownership | 0.26 |
| Motor wait | 0.64 |
| Seek to 255 | 1.38 |
| Command encode | 0.84 |
| Command DMA | 2.26 |
| ACK settle | 2.56 |
| Status capture | 18.30 |
| Status decode | 4.92 |
| Data capture | 18.60 |
| Data decode | 15.22 |
| Parser | 10.66 |
| Seek to zero | 1.34 |
| Restore / verify | 0.78 |
| Model / splash end | 0.30 |
| First menu draw | 0.24 |
| **Total** | **79.24** |

| Group | Seconds | Share |
| --- | ---: | ---: |
| Status + data capture | 36.90 | 46.57% |
| Status + data scan/decode/CRC/copy | 20.14 | 25.42% |
| Parser | 10.66 | 13.45% |
| All remaining phases | 11.54 | 14.56% |

Counter relationships reconcile without unexplained extra captures:

- 1 MBR + 1 BPB + 2 root + 6 FAT + 438 file reads = **448 logical requests**.
- 384 capture-cache hits + 64 misses = the same 448 requests.
- 224,021 parser-input bytes require exactly 438 512-byte file reads.
- 64 SET_LBA attempts = 64 command DMA starts = 64 fresh data captures.
- 65 status captures = one initial probe plus one acknowledgement per command.
- DMA timeouts, ACK retries and decode failures are all **zero**.
- Both outbound and return seeks count 255 STEP pulses.

The 64 window selections exceed the ideal aligned file-only minimum of 55 by
nine. That difference includes metadata and possible alignment/window revisits;
the photos do not provide the LBA sequence needed to assign each extra window.
There is no observed retry storm. A separate FAT cache can reduce repeated
metadata work, but only six FAT reads were issued in this run. It is not the
main measured cost.

Status and data captures average 281.54 ms and 290.63 ms respectively. The
fixed 8,192-word capture and inspected FlashFloppy MFM 2-microsecond bit cell
imply 262.144 ms of encoded data alone. Across 129 captures that is about
33.82 seconds before sync and scheduling, consistent with the measured
36.90 seconds. These values describe the current floppy transfer path; they
do not measure the USB stick's bulk read speed.

Status scan/decode averages 75.69 ms per capture, versus 19.46 ms for the
emulator's early-position synthetic status. The difference is real at the
bucket level; capture position, C scan distance, ID checks, interrupt load
and memory placement were not separately measured. Do not attribute all of
it to one cause. Data scan/decode averages 33.97 ms per logical request.
The ordinary parser still consumes 10.66 seconds. Encoding now totals only
0.84 seconds for all 64 commands.

Relative to the earlier approximate 160-second splash-to-menu report, this
run is about twice as fast. Observation boundaries differ slightly because
the new ledger includes splash setup; there is no timed old-code ledger
that assigns the improvement to individual changes. One successful catalog
transfer is not a game-launch or release-qualification result. Exact physical
ROM/memory layout and the displayed menu count are not established by these
two diagnostic photos.

Next work should finish the bounded MFM scanner/ID path and measure parser hot
loops, preserving the existing CRC/freshness checks. Compression can reduce
the dominant capture count; its native decrunch/CRC/parse cost must be measured
separately. Assembler alone cannot remove the approximately 34 seconds of
encoded transfer implied by this unchanged 129-buffer workload. Shortening
captures or consuming potentially mixed pre-ACK data requires separate
protocol evidence and remains a separate experiment.

The loading problem remains: 79 seconds is substantially better, but still
far from the intended quick library startup. No additional emulator runs,
runtime changes, firmware updates, USB writes or archive rebuilds were made
while recording this evidence.

## Scanner/parser follow-up

The [completed scanner and parser update](scanner-parser-optimization.md)
moves the remaining sync/ID/ID-CRC path into assembler and reduces native
full-catalog parsing from 10.47 to 7.08 seconds. Its ADF was copied and ejected;
its [real-Amiga result](scanner-parser-optimization.md#real-amiga-result-6446-seconds)
is now 64.46 seconds with the same counters and zero recorded failures. The 79.24-second ledger above continues
to describe the earlier image, not the new build.
