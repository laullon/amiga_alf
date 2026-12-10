# 68000 assembly and startup performance plan

Status: bounded timing ledger, complete scanner/ID kernels and optimized parser implemented, 2026-12-10. See [measured implementation and hardware test](mfm-timing-results.md). The detailed plan below records the original gates. The first hardware catalog run now reports 79.24 seconds; game launch/return and broader qualification remain open.

## Problem and evidence

A 160-second splash-to-library load is an unresolved performance problem. The earlier codec and compression microbenchmarks do not account for that complete hardware run. Do not treat a projected transfer saving or a faster isolated loop as an explanation of all 160 seconds.

The deployed baseline is `69b9076`, with the 224,021-byte, 3,145-entry catalog. [Existing measurements](catalog-loading-performance.md) include about 1.22 seconds to decode eight sectors from a representative synthetic capture and about 10.6 seconds for full text parsing/setup. Those are emulator measurements, not a hardware phase trace.

Inspection of the pinned compiler's actual `-m68000 -Os` output confirms:

- `_field_crc` calls `_mfm_byte` and `_crc_byte` for each encoded byte.
- `_crc_byte` loops over eight bits, saves a register and uses a stack temporary.
- `_encode_mfm` saves/restores six registers on every call; the command writer calls it for individual bytes.
- Successful payloads are decoded once for their CRC and again for their output bytes.
- The current `read_sector` starts at the beginning of the same captured buffer for each requested sector.

The generated listing is retained locally at `build/assembly-review/alf_mfm-current.s`. A comparison with per-file speed optimization is part of the baseline investigation; it is not a substitute for the requested assembly work.

## 1. Account for the entire hardware load

Before claiming an end-to-end fix, collect a non-overlapping timing ledger from splash appearance through completion of the first menu frame:

| Phase | Measurements |
| --- | --- |
| Splash preparation | Setup time; allocation results; relevant memory placement |
| Launcher disk validation | Fresh boot read, motor operations and elapsed synchronous OS I/O |
| Enter Direct Access | Motor wait, seek pulses and elapsed seek |
| Read catalog | Top-level service time, separated as below |
| Leave Direct Access | Return seek, motor stop and resource handoff |
| Verify launcher restored | Fresh OS read and its latency |
| Finish library | Parser finalization, model binding, row preparation and first completed draw |

Inside the catalog service, record:

- Logical sector requests and their purpose: MBR/BPB, root directory, FAT chain or catalog data.
- SET_LBA count, requested window bases, cache hits/misses and repeated LBAs/windows.
- Command encoding time, command DMA wait, fixed acknowledgement wait, status capture wait and status decode time.
- Fresh data captures, recaptures, capture timeouts, missing sectors, CRC failures and acknowledgement retries.
- Data decode/CRC/copy time and parser-consumer time.
- An explicit unaccounted remainder rather than forcing everything into an expected category.

Counters and elapsed totals must have bounded memory use. Keep a short optional 32-bit LBA trace for diagnosing repeated windows; do not make catalog size imply an unbounded log. Measure actual command/capture counts rather than assuming the 55 minimum data windows equal the total transactions.

Nested timings must not be added twice. The sum of exclusive phases plus the explicit remainder must reconcile with the top-level duration within the documented clock resolution and observation boundary. First validate timer rollover and resolution. A long load can be measured with VBlank resolution; sub-millisecond kernel measurements need repeated batches or a validated finer timer. Do not borrow CIA timers owned by the OS or drive service.

Compare the identical read workload with splash animation enabled and disabled. Record the machine's actual memory configuration; examine both the existing 512 KiB Chip + 512 KiB slow profile and, where appropriate, a 1 MiB Chip profile. Fast RAM must not become a hidden runtime requirement.

Diagnostic results should be accessible after loading, without printing inside byte loops. Keep one official product and the existing emulator tests; avoid bringing back the old collection of named hardware test images. Diagnostics may add an explicit development switch/summary, not normal-user implementation detail.

Assembly prototyping can proceed with recorded/synthetic buffers while the hardware ledger is being prepared. Hardware accounting remains a gate for any claim about the full startup time.

## 2. First assembly work: MFM data path

Implement focused plain-68000 kernels with C wrappers and clear contracts. Proposed locations are `amiga/asm/mfm_decode.S`, `amiga/asm/mfm_encode.S`, and shared interface declarations in `amiga/include/alf_mfm.h`; names remain provisional until the ABI harness is in place.

### Decode, CRC and copy together

- Scan ID/data marks with bounded pointers and the same cylinder/head/sector/size and gap checks.
- Extract each data byte once, update CRC-16 in registers and copy the same byte to output.
- Use lookup tables where profitable. Preserve the existing polynomial, initial state, sync-byte treatment and CRC acceptance rules.
- Remove per-byte subroutine calls and stack spills.
- Advance through the current capture using a validated cursor or equivalent single-pass index. Repeatedly restarting at word zero is wasted work regardless of implementation language.
- Invalidate cursor/index state whenever the underlying buffer is replaced or overwritten, including captures and command encoding. Never reuse an offset across an LBA/buffer generation change.
- Handle capture wrap, truncated fields, duplicate sectors and a later valid copy after a corrupt one. Define which buffer contents are meaningful after an error.

### Command encoding

- Encode the full command field in one register-oriented loop.
- Carry the previous data bit between bytes and preserve all current mark, gap, sync and CRC bytes.
- Save required registers once per command, not once per byte.
- Compare every encoded word with independent golden vectors before using it for a physical command. Differential comparison must not send commands twice.

Initial engineering budgets, subject to the same PAL A500/1 MB measurement profile, are at most 200 ms for an eight-sector decode workload and at most 10 ms for a command encode. These are goals, not achieved figures or release promises. Retain the former results if a target is missed; investigate the cause rather than weakening checks to reach a number.

Keep the hardware-tested STEP pacing and controller/resource ownership in C during this work. The previous timing regression makes changes to seek delays, motor waits, acknowledgement freshness and buffer decoding separate experiments.

## 3. Subsequent assembly candidates

Split and measure the remaining CPU phases before setting their order:

1. CRC-32 over an ADF verification buffer or a decompressed block.
2. Bounded LZ4 block decrunching, with literal copies and overlap-safe forward match copies.
3. Catalog byte scanning, hexadecimal conversion and field copying if parsing remains significant.

The previous LZ4 result includes decrunching, CRC and parsing together; it is not a measurement of the decruncher alone. Separate them before attributing all 19.5 seconds to compression.

For LZ4, test offsets 1, 2 and 3, overlapping copies, extended lengths, short final chunks and malformed offsets. Wider copies require valid alignment and must not read bytes that an overlapping match has not produced yet. C retains the format/state machine and bounds checks unless profiling justifies moving a specific validated part.

Compression integration remains a separate change with one supported external catalog format. Do not combine assembly, new framing, altered transport windows and reduced waits into a single hardware comparison.

## 4. ABI, build and memory rules

- Use the existing GNU assembler through the pinned Amiga GCC toolchain and preprocessed `.S` files. Target `-m68000`; no 68020-only instructions or new runtime assembler dependency.
- Confirm each interface against generated C callers. Narrow parameters are right-justified in their stack slots; do not guess their offsets. Prefer explicit 32-bit internal scalar arguments where that simplifies the bridge.
- Return the declared full-width result in D0 and explicitly clear or extend narrow values before wider indexing; preserve callee-saved D2–D7/A2–A6, including A4/A6 conventions. Test all early exits and stack balance.
- Keep hot-loop state in registers. Document register roles, input/output ranges, clobbers, stack use and failure behavior next to each entry point.
- Preserve interrupts and the existing VBlank register contract. No OS calls, allocation, graphics operations or per-byte diagnostics inside a kernel.
- DMA buffers stay in Chip RAM. Do not assume that public buffers or tables are in uncontended Fast RAM.
- Raw MFM words must be even-aligned. Public byte/CRC APIs must retain their documented alignment behavior, including odd byte pointers where allowed.
- Guard zero lengths before DBRA loops; handle lengths beyond 65,535 correctly wherever the interface permits them.
- Respect the boot loader's supported HUNK/RELOC32 subset and hunk size bounds. Verify table addressing/relocation after linking, rather than assuming an arbitrary PC-relative displacement is safe.
- Keep a single official runtime backend after qualification. Portable C implementations remain test oracles, not an expanding set of user-facing builds.

## 5. Correctness and performance gates

Before deployment:

1. Keep the existing independent MFM/CRC golden vectors and corrupt/truncated cases.
2. Add complete multi-sector captures with different rotational start positions, boundary cuts, duplicate IDs and invalid CRCs followed by valid copies.
3. Differentially compare C and assembly in the native emulator for deterministic randomized cases. Compare payload bytes on success and the defined status/error contract on failure; do not assume undefined failure-buffer contents are preserved. Check buffer canaries, supported odd/even pointers, preserved registers and stack balance. Host C tests alone cannot exercise a 68000 assembly backend.
4. Test realistic Chip/slow memory placement, not just a fast host compiler.
5. Run native KS1.3 and KS2.04 tests with 1 MB, active animation, the full catalog, and the maximum-ID cases.
6. On the Gotek, optionally run both decoders on the same captured buffer and compare their results in RAM. This needs no raw-capture export or writes to game images. Only one encoded command is sent.
7. Compare the same physical catalog and USB layout against the measured baseline. Record the exact image hash, totals, counters and failures.

Use a byte-for-byte identical workload for the first assembly comparison. Compression is then a second comparison. Hardware timings must reconcile before declaring that the 160-second problem is explained or resolved.

The physical baseline should be captured once before changing the implementation and repeated only if results or new changes justify it. Standard native tests remain development coverage; an ordinary emulator ADF does not emulate positive Direct Access.

## Delivery order

| Step | Reviewable result | Gate |
| --- | --- | --- |
| A | Full timing/counter specification, baseline listing and ABI harness | No silent time bucket; callers and preservation contract verified |
| B | Single-pass MFM decode/CRC assembly plus command encoder | Golden/differential/canary tests and measured kernel budgets |
| C | Native integration on both ROMs and memory profiles | Full UI and transport failure recovery remain correct |
| D | One controlled real-Gotek comparison | Measured total and phase ledger, same catalog and firmware |
| E | Profile-guided CRC-32/decrunch/parser work; then packed catalog integration | Each change has separate CPU, RAM and hardware evidence |

Do not flash firmware for this plan. A future requested hardware build will be copied, verified and safely ejected with test steps; game data is preserved. The starter ZIP is updated only on release.

## Code-review map

- [Current raw codec](../amiga/src/alf_mfm.c): bit extraction, CRC, scanning and encoding.
- [Codec interface](../amiga/include/alf_mfm.h): current buffer and return-value contracts.
- [Transport](../amiga/flashfloppy/transport.c): waits, captures, SET_LBA and cached reads.
- [FAT stream](../amiga/src/alf_fat32.c): file and metadata request order.
- [Native entry/interrupt code](../amiga/ui/start.S): existing assembly and register preservation.
- [Build](../tools/build_ui.py): optimization flags, compiler/assembler integration and HUNK validation.
- [Independent vectors](../amiga/tests/test_mfm.c): framing, expected CRCs and failure cases.

The [scanner/parser follow-up](scanner-parser-optimization.md) completes the
remaining scan/ID work and documents the current native parser improvement.
Its first hardware startup is now 64.46 seconds against the earlier
79.24-second comparison baseline. Broader hardware qualification remains open.
