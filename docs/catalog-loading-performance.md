# Catalog loading investigation — 2026-12-10

Status: the [first MFM assembler kernels and timing ledger](mfm-timing-results.md),
completed scanner/parser and bounded compressed runtime are implemented. Physical
startup progressed from 79.24 to 64.46 to **49.76 seconds**. The latest compressed
run has 38 LBA selections instead of 64, 77 captures instead of 129 and zero
recorded transport failures. Earlier experiments below remain historical.

The user measured **160 seconds from the Copper Dreams splash to the library** with the full catalog. This excludes the initial Gotek directory scan before the Amiga launcher starts. That earlier deployed source was `69b9076`; its catalog is 224,021 bytes, 3,145 records and at least 55 aligned 4 KiB Direct Access windows. No game images are fingerprinted during this load: the mounted game is checked only after Play.

## Where time goes

The production reader exchanges SET_LBA/status and a fresh raw capture for each new eight-sector window. Each 8,192-word capture contains 131,072 encoded bits. In inspected FlashFloppy v3.44 source the MFM bit cell is 2 microseconds, so the DMA capture alone is about 262 ms before sync/OS overhead. The extra capture after acknowledgement prevents old LBA data being consumed as new data. FAT/root lookups and cluster transitions require additional windows.

The native codec also does substantial work. Isolated benchmarks with the existing splash active on the PAL A500/1 MB/Kickstart 1.3 profile measured:

| Work | Pre-assembly C baseline | CRC lookup prototype |
| --- | ---: | ---: |
| Decode one synthetic status sector | 96.64 ms | 53.50 ms |
| Decode all eight data sectors from a representative raw capture | 1,219.46 ms | 862.91 ms |
| Encode a 512-byte command | 188.99 ms | 133.12 ms |
| Allocate, parse and bind the actual complete text fixture | 10,607.62 ms | 10,624.26 ms |

Multiplying 1.22 seconds by 55 windows suggests roughly 67 seconds of decoder work, but this is an extrapolation from a synthetic capture, not a traced hardware breakdown. Real capture phase, cache misses, FAT requests, retries and memory access can change it. That baseline uses bitwise CRC-16 and scans raw captures again for each requested sector. The game's separate CRC-32 verification is already deferred until launch. Moving protocol CRC checks after menu creation would not address these distinctions; table calculation retains the same check.

## Compression experiments

The following sizes include an experimental 12-byte header and an 8-byte length/CRC header for each independent 16 KiB block. The LZ4 prototype uses two fixed scratch buffers totaling 32,848 bytes and never holds a full decompressed catalog copy.

| Representation | Bytes | Minimum 4 KiB windows | Native decrunch + CRC + parse |
| --- | ---: | ---: | ---: |
| Existing text | 224,021 | 55 | About 10.6 s for normal parse/setup |
| Independent raw-DEFLATE chunks, zlib level 9 | 89,597 | 22 | 69.30 s with the tested tiny C decoder |
| Independent LZ4-HC chunks | 122,182 | 30 | 19.52 s on KS1.3; 20.04 s on KS2.04 |

The DEFLATE prototype used unmodified [tinf](https://github.com/jibsen/tinf) source pinned at `57ffa1f1d5e3dde19011b2127bd26d01689b694b`, with its license retained in the temporary research checkout. Its two signedness warnings were allowed in this isolated experiment; no vendor source or warning suppression entered the project. Its result does not establish that every DEFLATE or assembly decruncher is slow.

LZ4 uses a byte-oriented block encoding described in the [upstream block specification](https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md). Host compression/reference decoding used the locally installed LZ4 1.10.0 library. The bounded native prototype uses byte copies and checks input, output and match-distance limits. Every decoded block was checked against its independently generated CRC-32, then fed to the existing parser. The native test required exactly 3,145 records and concurrently checked room for the real DMA-sized Chip RAM buffer. Both 1 MB ROM profiles passed. Host reference decompression matched every original byte.

The compressed-data tests did not model Direct Access I/O. Their 19.5/20.0 seconds include decrunching, block CRC and parsing; they must not be added to the uncompressed parse time again. The surrounding scripted UI used its small eight-entry fixture; the separate compression checkpoint parsed and verified the complete 3,145-entry payload. No claim is made that the production loader already accepts this prototype container.

A further host-only experiment with fixed binary records plus LZ4 produced 100,124 bytes/25 windows. Record layout, validation, native timing and portability for that variant have not been qualified; it is not a selected format.

## Next implementation boundaries

Chunked LZ4 is a useful candidate: 45% fewer minimum data windows with a measured, bounded CPU and RAM cost. Integrating a packed reader/writer must preserve one supported external catalog format, data bounds, transport CRCs, game verification and the existing launch/return path. Reusing or advancing through decoded data can separately remove repeated raw scans. Actual improvement must then be measured on the Gotek; these experiments do not promise a new total startup time.

The investigation ran in an isolated source snapshot under `/private/tmp`. Raw timings, codec fixture/source snapshots, a proposed packed byte stream and its summary are retained privately under ignored `build/catalog-performance/`. The official ADF, USB contents and starter ZIP were not changed during these experiments. ROMs and library contents remain local.

## Assembly follow-up

The user requested assembly planning after reviewing the unresolved 160-second result. The [68000 plan](68000-assembly-plan.md) starts with complete hardware accounting and then fused MFM/CRC and bulk command kernels. [ADR 0010](adr/0010-68000-hot-paths.md) records the direction; compression and protocol changes remain separate comparisons.

The first implemented assembler comparison, full KS1.3 validation, exclusive
F10 phase/counter definitions and verified USB deployment are recorded in
[the MFM timing results](mfm-timing-results.md). The new measurements retain
CRC checks and the post-ACK freshness capture. A subsequent hardware report now
establishes a 79.24-second instrumented startup on that setup, without recording
an old-code phase ledger or proving broader compatibility. The [independent review assessment](code-review-assessment-2026-12-10.md)
corrects several claims in the supplied performance review.

## Hardware ledger received

The [first real-Amiga timing result](mfm-timing-results.md#first-real-amiga-catalog-result)
accounts for all 79.24 seconds: 36.90 s of status/data captures, 20.14 s of
scan/decode/CRC/copy, 10.66 s parsing and 11.54 s in the other phases. It records
448 requests, 64 SET_LBA attempts, 384 capture-cache hits, 65 status captures
and 64 data captures, with no DMA timeout, ACK retry or decode failure. Six
FAT reads and nine selections above the aligned file-only minimum bound the
importance of metadata churn in this run. The current remaining CPU targets
are the C scanner/ID path and parsing; reducing capture count requires less
transferred data or a separately validated transport change. The earlier
160-second report remains an approximate comparison, not a phase baseline.

## Scanner/parser implementation

The [follow-up implementation](scanner-parser-optimization.md) completes the
bounded assembly scanner/ID CRC and adds one-pass field/numeric/newline helpers
for the ALF3 parser. Final native parsing is 7.075 seconds against 10.465 seconds
for the frozen old parser on the same full catalog. All records match. The
updated ADF was verified on the USB and ejected; its hardware F10 pages now
report 64.46 seconds against the 79.24-second baseline. Capture length,
transaction rules and compression are unchanged.

The [new hardware comparison](scanner-parser-optimization.md#real-amiga-result-6446-seconds)
saves 14.78 s overall: 11.56 s in scanning/decoding and 3.10 s in parsing,
with the remaining phases accounting for 0.12 s net. All 448 sector requests,
64 LBA selections and 129 captures remain; errors/retries are zero. Capture
waits total 36.92 s / 57.3% of startup. Reducing transferred data is now the
largest next candidate; existing compression prototypes still need runtime
integration and separate CPU/physical validation.

## Compressed runtime implemented

[ADR 0011](adr/0011-compressed-catalog.md) and the
[compressed catalog report](compressed-catalog.md) record the current ALZ1
implementation, bounded 68000 decruncher and full-library checks. This replaces
the earlier prototype-only status for LZ4 integration. The deployed compressed
file is 126,977 bytes versus 224,021 expanded, with 14 independent blocks. A
pure-Python compressor removes a native host dependency; the native packed
pipeline measures 13.362 seconds including block CRC and parsing. Its first
[physical startup](compressed-catalog.md#real-amiga-result-4976-seconds) is now
49.76 seconds, 14.70 seconds / 22.8% below the plain-catalog 64.46-second run.
Captures fall 36.92 to 22.02 s, scan/decode 8.58 to 5.28 s and parsing 7.56
to 6.84 s, while decrunch/CRC add 6.04 s. All phases and counters reconcile.
Earlier prototype measurements remain historical and describe different workloads.

The [next-step analysis](compression-followup-analysis.md) records host-only
binary layout experiments: column-organized fields pack to 91,531 bytes with
the existing compressor/16 KiB blocks, compared with 126,977 bytes for current
text. Native loading/validation performance remains unmeasured. CRC hot loops
and a separately validated larger DA window are further candidates. No runtime
or USB change was made while analyzing the new photos.
