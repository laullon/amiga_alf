# ADR 0011 — Compressed catalog with bounded 68000 decoding

Status: implemented for hardware testing. Date: 2026-12-10.

## Context

The latest real-Amiga load is 64.46 seconds. Status/data captures consume
36.92 seconds, with 64 window selections and 129 captures. The user requested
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
