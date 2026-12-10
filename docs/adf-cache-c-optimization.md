# C checksum and record-validation optimization — 2026-12-10

Historical stage: the [identifier-based automatic cache](identifier-based-adf-cache.md) is now implemented and emulator checked. Its ALZ2 format and no-body-CRC reuse policy supersede the corresponding proposal/baseline below. Measurements below retain their original scope; physical cache qualification remains pending.

Status: implemented and benchmarked in the read-only prepared-ADF emulator path.
Persistent caching, source-ID checks and writes remain a separate implementation.
The user requested C optimization followed by the same 4,096-game benchmark.

## Result

The final three cold boots each reached the menu in **24.741696 seconds**,
compared with **28.797120 seconds** in the [original benchmark](adf-cache-benchmark.md).
This saves **4.055424 seconds / 14.1% of elapsed startup time**. No catalog bytes,
record layout, cache offset, read chunk size or disk-speed setting changed.

| Work | Original C | Optimized C | Time saved |
| --- | ---: | ---: | ---: |
| Trackdisk reads | 16.284032 s | 16.308992 s | -0.024960 s |
| Whole-body CRC | 7.040448 s | 4.473024 s | 2.567424 s |
| Bounded record validation | 3.902976 s | 2.392320 s | 1.510656 s |
| Other copy/setup/UI work | 1.569664 s | 1.567360 s | 0.002304 s |
| **Total** | **28.797120 s** | **24.741696 s** | **4.055424 s** |

CRC time falls **36.5%**, validation **38.7%**. Together they save 4.078080 s;
small disk/UI scheduling differences account for the remainder. The inclusive
loader changes from 27.503360 to 23.446976 s. Reads remain 28 calls / 303,616
bytes, including the header. The header plus 303,104-byte payload is byte-for-byte
identical to the baseline image; body CRC remains `21984c03`.

The [structured evidence](research-results/2026-12-10-adf-cache-c-optimized.json)
contains exact samples, source/image hashes, old/new values and rejection reports.
The profile remains PAL A500, real/cycle-exact 68000, private KS1.3, 512 KiB Chip
plus 512 KiB slow RAM, 100% floppy speed, no Workbench/HDD and active Copper Dreams.
These are nominal 64-us PAL scanline timings, not host wall-clock measurements.
Identical deterministic emulator samples do not establish physical variability.

## C implementation

[alf_cache_checks.c](../amiga/src/alf_cache_checks.c) contains two stateless,
portable helpers, used by the benchmark and available for future cache loading.
Only this CPU unit requests O2 on GNU m68k. Transport, IRQ and wait code keeps
its existing Os setting. No hand-written assembly or reduced checks were added.

The CRC expands four byte updates into four independent table contributions.
Three extra immutable 256-entry tables advance each byte's contribution through
one, two or three following bytes. They add **3 KiB** and reuse the unchanged
1 KiB byte table from the existing disk code. Splitting the accumulator into
16-bit halves reduces repeated long shifts on a plain 68000. All input accesses
remain bytes, supporting odd pointers, strict aliasing and exact spans. A scalar
tail handles the final 0–3 bytes, including empty input. Polynomial, reflection,
initial/final XOR and output remain identical to zlib and the old routine.

[The generator](../tools/generate_cache_crc_tables.py) derives the constants from
polynomial `0xedb88320`. The generated include is committed; normal builds need
no generation step. `--check` detects stale/edited constants. The shared disk
CRC routine and existing assembly CRC table consumers are unchanged.

The validator uses a bounded 16-bit countdown for fields no wider than 24 bytes,
walks record pointers, folds printable ASCII into a byte-sized range comparison,
and checks zero-padding in four-byte groups with scalar tails. It checks every
required NUL, every padding byte and all previous scalar bounds. It returns the
same accepted prefix and performs no writes. Reporting stores the accepted count
once instead of updating the diagnostic structure on every record. It remains
the benchmark's selected field grammar, not a complete future cache specification.

An initial C pointer/end-loop trial reached 25.124032 s. Its validation cost was
2.759936 s. Inspecting generated code showed repeated pointer differences and
wide temporaries; the bounded countdown reduced those costs. A pre-vector
countdown trial measured 24.763072 s. The reported final sample set includes the
independent native vector harness, with its extra checks outside the timed span.
These development trials are not mixed with the three final samples.

## Preserved behavior and evidence

All **34 host tests** passed. New coverage includes:

- Independent zlib CRC comparisons at all short tail lengths and four pointer
  alignments, plus large boundaries through 512 KiB. Cases cross 65,536 groups
  and cover the full 303,104-byte catalog.
- **19,987** checks against a frozen old validator and an independent bitwise
  CRC, run with Os, O2 and ASan/UBSan. Every byte of a host record is mutated
  through every value, including padding, while comparing prefix results.
- **516 exact-span allocations** per host mode place the CRC input end at the
  allocation boundary; sanitizers check reads as well as undefined behavior.
- Reproducibility of the committed CRC tables from their generator.

Each final emulated 68000 run also passed **1,123 independent checks**: CRC tails
and all pointer alignments against the bitwise oracle, and bounded field/scalar
mutations against the frozen validator. These run after the completed-menu
timestamp, followed by verification of every UI-to-launch target mapping. They
are not charged to startup and are absent from ordinary/official builds.

All 4,096 loaded records, both allocation guards and all 4,096 launch targets
passed. UI reached ID 4,095; selection, favourite, modal and F10 restoration
pixel checks passed. Selection measured 33.344 ms in the final run. Hunks allocate
208,428 bytes, 4,780 more than the original benchmark including test code.
Records still reside at `0x0000e870` in Chip RAM. After scratch release, free
Chip/public memory is 161,872 / 414,304 bytes; public includes Chip. The maximum
array, splash, real target array and 11 KiB Chip scratch fit in the 1 MB profile.

Three actual-image rejection cases passed on the emulator:

1. Header count 4,095 with a recomputed header CRC: rejected after 512 bytes.
2. Payload corruption without updating its CRC: rejected after the full read.
3. Nonzero image-name padding with correct recomputed body and header CRCs:
   rejected by record validation after the full read, with zero accepted entries.

The benchmark image was restored and rehashed after intentional mutations.
Its final SHA-256 is `2daca18f377a6c9f2a0ab4258a57aacf4717b64acd9ff7a8faf2b01a305869d8`.
The official ADF rebuilt byte-identically as
`5ba012acc6449711b717e7be70f006275d2d8800d21577b1b79989336172964c`, and the ordinary
emulator smoke build compiled. Firmware, USB, games, private catalogs and the
starter ZIP are unchanged. No KS2.04 or AROS run was made.

## Reproduce and scope

```sh
python3 tools/generate_cache_crc_tables.py --check
python3 -m unittest discover -s tests -v
python3 tools/build_ui.py --emulator --smoke --adf-cache-benchmark
python3 tools/smoke_ui.py --adf-cache-benchmark --output build/adf-cache-c-optimized
```

The same developer benchmark commands now use the optimized helpers. Baseline
source is preserved at `c011e15`; its JSON/captures are historical evidence. ROMs,
large generated images, transcripts and framebuffer captures remain local.

The measured span still begins at splash setup and ends at the completed menu.
It excludes ROM/executable boot, screen/font creation, external USB/DA source-ID
checks, cache writes and refresh parsing. About **66%** of the remaining time is
ordinary floppy I/O. This result establishes faster C cache checks; it does not
integrate automatic caching or qualify ADF write persistence on a real Gotek.
