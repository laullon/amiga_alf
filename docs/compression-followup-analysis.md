# Next catalog-loading optimizations — 2026-12-10

Status: analysis and host-only size experiments. No runtime, ADF, USB, firmware
or starter archive was changed for this investigation.

The [new hardware result](compressed-catalog.md#real-amiga-result-4976-seconds)
is 49.76 seconds, 14.70 seconds below the 64.46-second plain-catalog run.
All 20 phases reconcile and all reported transport failure counters are zero.
The remaining costs are captures 22.02 s, MFM scan/decode/CRC/copy 5.28 s,
text parsing 6.84 s, decrunching 2.46 s, block CRC 3.58 s and other phases 9.58 s.
Use these measured buckets to rank changes; no new total is predicted here.

Subsequent user proposal: [cache prepared records inside the boot ADF](adf-catalog-cache-proposal.md)
and rebuild only when a host-generated source ID changes. This deserves evaluation
before further hot-loop tuning: it can avoid repeated whole-catalog transfers
and parsing. It remains a proposal; the recommendations below describe the
uncached full-load path and may become refresh-only optimizations.

## 1. Prototype preprocessed binary fields

The packed catalog still expands to ALF3 text. The 68000 then finds delimiters,
validates and copies strings, converts ASCII CRC/decimal fields and builds
records. Moving numeric conversion and field organization to the desktop
writer could reduce both transferred bytes and the remaining 6.84-second parser
cost. Native input validation, range checks, bounded copies and failure handling
must remain; preprocessed bytes cannot simply be trusted or cast to a C struct.

Host-only experiments used the exact 224,021-byte, 3,145-record catalog from
the deployed build and the same production compressor/16 KiB block size.
Each experimental record explicitly serializes 74 bytes: title 24, folder 9,
image 13, cylinder CRC 4, sample CRC 4, sample sector 2, disks 1, genre 10,
year 5, category 1 and favourite 1. Integers are big-endian and strings are
NUL-padded; omitted year is '-'. Category mapping matches the current parser.
An 8-byte experimental header contains ALB1/ALB2 plus the big-endian record
count. These payload identifiers are research markers, not supported formats.

The fixed-record variant stores each record contiguously. The column variant
stores all titles, then all folders, then all images, and so on. Grouping similar
fields improves LZ4 matches while allowing a future bounded loader to scatter
verified block contents into the existing allocated game array.

| Host-only decoded layout | Expanded bytes | Packed bytes, current compressor | Minimum file-only 4 KiB windows |
| --- | ---: | ---: | ---: |
| Current ALF3 text | 224,021 | 126,977 | 32 |
| Fixed binary records | 232,738 | 103,375 | 26 |
| Binary columns | 232,738 | **91,531** | **23** |

The column variant saves **35,446 bytes / 27.9%** of the packed file and nine
ideal file-only windows. Actual current commands are 38, including metadata,
misalignment and revisits; 23 is not a predicted total command count. The
binary payload is slightly larger when expanded and spans 15 blocks instead
of 14, so block CRC work does not automatically decrease. The size experiment
retains 16 KiB blocks and does not require enlarging the current two scratch
buffers. Any additional loader state and final memory headroom need native checks.

Every candidate block was decoded back to its input. Transposing the column
payload back to fixed records matches every byte. CRC-32 over the 3,145 fixed
record bodies is `b07f6134`, matching the previously measured native populated
record checksum. This supports semantic equivalence of the host layout, not
correctness or speed of a future native loader. Sizes and checks are preserved
in the [research record](research-results/2026-12-10-catalog-layout-size.json).
Catalog contents and unsupported experimental containers remain ignored under
`build/compression-followup/`.

Recommended next implementation: qualify one binary payload with native
streaming validation and record comparison, keeping JSON as the editable source
and one supported USB format. Compare complete packed pipelines with the same
input, not parsing alone. Then obtain the real-Amiga F10 result. Do not retain
ALF3/ALB1/ALB2 as parallel user-facing choices merely because they were prototypes.

## 2. Tune CRC hot loops without changing transport

In [the MFM assembly](../amiga/asm/mfm_68000.S), `DECODE_CRC` shifts the CRC by
eight bits twice for each decoded byte. The encoder already uses split high/low
byte tables to avoid that work. Benchmark the same representation in the data
decoder, preserving the fused extraction/copy and all CRC checks. DATA DECODE
currently costs 4.32 s; STATUS DECODE costs 0.96 s and includes scanner/ID work.
Those entire buckets are upper bounds, not predicted savings from a CRC change.

The [block CRC loop](../amiga/asm/lz4_68000.S) also updates one byte at a time
and shifts the 32-bit accumulator by eight. Unrolling or processing several
bytes with an appropriate table layout may reduce its 3.58 s cost, with code,
RAM and memory-access tradeoffs. Measure on plain 68000 with the splash active;
retain scalar/reference comparisons, alignment/overlap/bounds cases, canaries
and saved-register/stack checks. Keep corruption detection before publication
of launchable records. The 2.46-second decrunch loop is a smaller immediate target.

## 3. Investigate larger Direct Access windows separately

Verified source fact: pinned FlashFloppy v3.44
[`process_wdata`, SET_LBA](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/image/da.c#L491-L501)
sets `nr_sec` from command `param[5]`, defaulting to eight in MFM when zero.
The source therefore supports an explicit data-sector count. This is not a
hardware pass for ALF using 16-sector windows.

ALF currently leaves that parameter zero, aligns LBA windows to eight sectors,
requires a reply reporting eight, captures 8,192 words and retains a separate
fresh capture after ACK. A 16-sector experiment requires coordinated command,
reply, alignment/cache/cursor, capture bounds and Chip RAM changes. Preserve
ACK validation, old/new LBA freshness protection and proven STEP pacing.

The same pinned source defines a default track period of 6,260 encoded words:
146 index words + nine sectors of 658 words + 192 trailing words. Sixteen data
sectors plus status would make 11,524 words. Keeping the current 8,192-word
capture would therefore be insufficient. Larger captures cost more time and
RAM, so halving command count does not halve capture time.

At the inspected 2 microseconds per encoded bit, the current capture's 8,192
words alone take 262.144 ms. Across 77 captures that is about 20.19 seconds,
close to the observed 22.02 s after synchronization/scheduling overhead. This
is a physical transport cost, not unexplained CPU time. Shorter default-window
captures also need a proof covering worst-case rotational phase and complete
ID/data fields; a clean run does not justify removing that margin.

Before implementation, model complete track rotations and capture cuts, validate
larger-window parsing and DMA bounds, and check 1 MB memory placement with
records/splash/decrunch scratch alive. Then test on the real Gotek; ordinary
floppy emulation does not prove a successful DA exchange.

## Lower-priority size/cache options

A stronger compressor alone has a smaller measured size benefit. Installed
liblz4 1.10.0 HC level 12 produced these additional host-only sizes:

| Layout | HC, independent 16 KiB blocks | Minimum windows | HC, independent 32 KiB blocks | Minimum windows |
| --- | ---: | ---: | ---: | ---: |
| Current text | 122,182 | 30 | 117,529 | 29 |
| Fixed records | 100,017 | 25 | 96,853 | 24 |
| Binary columns | 88,780 | 22 | 86,780 | 22 |

These sizes include container/block headers and independently decoded correctly.
HC adds a host dependency unless reimplemented; it saves only two ideal windows
on current text versus nine from column organization with the existing compressor.
32 KiB blocks need changed format/decoder bounds and roughly another 33 KiB of
scratch, while providing modest extra size benefit. The current decoder rejects
them. Keep 16 KiB as the first binary-loader comparison.

Only three FAT-sector requests remain. A small FAT cache could help if an LBA
trace demonstrates repeated sectors, but it does not explain most of this load.
Capture-cache hits mean reuse of a raw window, not necessarily duplicate decode
of the same payload. Do not infer a 218-sector redundant-decode problem from
that counter alone.

If the eventual goal is a menu within a few seconds for the entire collection,
consider loading a minimal display index first and remaining details on demand.
That is a separate startup behavior/design change. Fully reading and verifying
every record over the current floppy transport retains a substantial lower bound.
