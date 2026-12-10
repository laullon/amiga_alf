# ADR 0011 — Compressed catalog with bounded 68000 decoding

Status: implemented; first hardware startup recorded. Date: 2026-12-10.
The ALZ1 header/repeated-load policy is superseded by [ADR 0012](0012-identifier-based-adf-cache.md). The LZ4 block/ALF3 and fresh-import checks remain in use. The measurements below are historical.

## Context

At decision time, the latest real-Amiga load was 64.46 seconds. Status/data
captures consumed 36.92 seconds, with 64 window selections and 129 captures. The user requested
compressed loading and a fast assembler decruncher. Earlier C compression
experiments are not a production implementation or an end-to-end result.

## Decision

Use one current USB catalog, `ALFCAT.BIN`, containing ALZ1 independent 16 KiB
raw-LZ4 blocks. The decoded payload retains the ALF3 grammar. No plaintext USB
fallback is provided. JSON remains the editable source; the existing generator
now writes compressed bytes. Replace the ADF and catalog as a matched pair.

Use a deterministic pure-Python match-chain compressor so generating a catalog
requires no native LZ4 library or Python package. Implement the 68000 decoder,
alignment-safe copy loops and CRC-32 loop in original project code. Keep C for
container framing, bounds/state, FAT, parsing orchestration and driver ownership.
Each decoded block must pass its CRC before feeding the parser. Retain the
proven transport CRCs, fresh capture after ACK, STEP waits and game fingerprints.

One fixed stream allocation contains 16,464 packed bytes, 16,384 raw bytes and
small metadata. No full expanded text or cross-block dictionary is retained.
F10 distinguishes decrunch, block CRC, parser, compressed bytes, expanded bytes
and verified block count; the ledger schema advances to version 2.

## Consequences

Old text catalogs require their old ADF; no pre-release compatibility matrix
is kept. Backups preserve the matched prior pair. Existing starter ZIPs stay
unchanged until an explicit release; the packager prepares BIN for future ones.
LZ4 costs CPU/RAM while reducing transfers. Keep its native and hardware costs
separate, and measure against the 64.46-second run. Native checks cover overlap,
alignment, malformed input, exact bounds, CRCs, ABI and memory headroom.

The [implementation report](../compressed-catalog.md) defines the byte format,
measurements, test evidence, deployment hashes and rollback.

## First hardware outcome

The [compressed startup](../compressed-catalog.md#real-amiga-result-4976-seconds)
reports 49.76 seconds versus 64.46 seconds, with 14 verified blocks and zero
recorded transport failures. All phases and counts reconcile. This supports
compressed startup on the tested setup; game launch/return, repeatability and
broader compatibility remain separate checks. Host-only binary payload size
experiments are [follow-up research](../compression-followup-analysis.md), not
a change to this implemented ALZ1/ALF3 decision.
