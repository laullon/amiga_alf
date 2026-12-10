# Prepared ADF catalog benchmark — 2026-12-10

Historical stage: the [identifier-based automatic cache](identifier-based-adf-cache.md) is now implemented and emulator checked. Its ALZ2 format and no-body-CRC reuse policy supersede the corresponding proposal/baseline below. Measurements below retain their original scope; physical cache qualification remains pending.

Status: a read-only emulator proof, not integrated persistent caching. The user
requested loading 4,096 prepared games from the ADF before committing to the
[cache design](adf-catalog-cache-proposal.md). Desktop pre-filling remains an
optional advanced workflow; normal users should get automatic cache creation
and refresh. Patching prepared data into an existing ADF does not require a
compiler, although building this developer benchmark executable does.

The C follow-up now reports **24.741696 seconds** with the same payload and
checks. See [the optimization report](adf-cache-c-optimization.md). Values below
preserve the original `c011e15` baseline; the reproduction commands now run the
optimized implementation rather than recreating that historical binary.

## Result

Three cold starts of the final benchmark image each measured **28.797 seconds**
from splash setup through the completed menu, including load, checks and UI
preparation. The cache loading routine itself measured **27.503 seconds**.
These are nominal emulated PAL timings, not host wall-clock or physical results.

| Exclusive work | Seconds |
| --- | ---: |
| Actual trackdisk reads, including header | 16.284 |
| Copy Chip buffer into record allocation | 0.254 |
| Plain C whole-body CRC-32 | 7.040 |
| Bounded record/field validation | 3.903 |
| Bind records to UI and launch targets | 0.238 |
| Model setup and splash end | 0.168 |
| First completed menu draw | 0.242 |
| Splash setup | 0.645 |
| Other allocation/header/control overhead | 0.023 |
| **Total, before rounding** | **28.797** |

The full [structured result](research-results/2026-12-10-adf-cache-4096.json)
preserves all raw scanline counts, exact millisecond values, source hashes,
build identity, scopes and negative tests. The header sub-timer overlaps the
first read, and the inclusive loader total overlaps its read/copy/check phases;
do not add those extra totals to the exclusive table.

The emulator uses a PAL A500, plain 68000 at real/cycle-exact speed, 512 KiB
Chip + 512 KiB slow RAM, a private Kickstart 1.3 ROM and **100% floppy speed**.
The effective FS-UAE config was checked after launch. No Workbench/HDD or
accelerated floppy setting is used. Copper Dreams runs during the actual load;
the emulator's usual six-second simulated read is omitted for this benchmark.

## What was read

The developer fixture generator explicitly serializes 4,096 pointer-free,
big-endian, 74-byte records. The **303,104-byte payload** plus its 512-byte header
is written into unused ADF sectors beginning at cylinder eight / byte 90,112.
This offset is benchmark-specific, not an accepted persistent-cache allocation.
The builder rejects executable overlap or image overflow and preserves boot
sectors/checksum. There are no game files, screenshots or private library data.

The executable contains neither a compiled record array nor a parsed text
fixture. It reads through the inherited boot `trackdisk.device` request using
`CMD_READ`, with **28 reads / 303,616 bytes**: one header and 27 body chunks.
An 11 KiB Chip buffer is reused. `CMD_CLEAR` runs once before the header; the
OS track buffer stays valid between adjacent reads. No write command is sent.
The raw record-body CRC is `21984c03` and all accepted bytes match the generated
fixture's checksum.

New benchmark code is C; it uses the existing plain C CRC table routine and
Kickstart's CopyMem. Static size/field-offset checks guard bulk copying into
the 68000 inline record layout. Validation checks bounded printable/NUL/padded
strings and selected scalar ranges; this is not yet a qualified production
cache grammar. Cache IDs, writes, version migrations and full recovery are
outside this proof.

## Memory and UI checks

The official transport is linked, and all 4,096 launch targets are populated
and independently compared with the prepared records. This prevents compiler
removal of emulator-only unused target stores from hiding the real allocation
cost. The final executable's allocated hunks are 203,648 bytes. The 303,104-byte
record allocation plus its two eight-byte guards fits alongside the normal UI,
active splash and 11 KiB I/O scratch on the 1 MB profile.

Records land at `0x0000e870`, in Chip RAM. After scratch release, AvailMem reports
161,872 free Chip bytes and 419,088 total public bytes; the second figure includes
Chip memory and must not be added to the first. Scratch allocation succeeded
while records and splash were live. The independent all-target comparison runs
after the completed-menu timer, keeping extra test verification out of startup.

All 4,096 records and both guards passed. Native UI reached ID **4,095** and
selection redraw measured **31.296 ms**. Pixel checks passed for selection,
favourite updates, dialog dismissal and F10 report restoration. These operations
use the shared model/renderer; launch remains simulated in this emulator test.

An initial stripped emulator trial measured 28.739 seconds, but its launch-target
array had been optimized away and records landed in slow RAM. It was excluded
from the reported final sample set. Keeping the real arrays and linking the
transport made the memory test representative; the final three cold boots were
identical. Deterministic emulator repetition does not measure physical variance.

## Rejection and isolation checks

All **31 host tests** passed, including explicit record/header serialization,
all 4,096 entries, boot checksum preservation, executable overlap, image bounds,
and rejection of benchmark flags in official/probe builds. The official ADF
rebuilt byte-identically; the ordinary emulator smoke build also compiled.

Two intentional emulator-only image mutations were rejected:

- A header count changed to 4,095, with its header CRC recalculated, failed after
  reading only the 512-byte header. This tests the count bound independently of
  header CRC rejection.
- A payload byte changed without updating its CRC failed the whole-body check
  after reading all 303,616 bytes. No records were accepted for the menu.

The original benchmark image was restored and its SHA-256 rechecked after the
negative tests. The final benchmark image hash is
`329fc3869bab6bbc1f1d790c6518ac72cdcdb5e1a17cd96e402d8b108c2ce494`.
The official ADF remains
`5ba012acc6449711b717e7be70f006275d2d8800d21577b1b79989336172964c`.
The starter ZIP, USB contents, games and firmware remain unchanged. No KS2.04
or AROS test was run.

## Reproduce

From the repository, with the local toolchain, licensed KS1.3 and FS-UAE already
configured as described in [emulator testing](emulator-testing.md):

```sh
python3 tools/build_ui.py --emulator --smoke --adf-cache-benchmark
python3 tools/smoke_ui.py --adf-cache-benchmark --output build/adf-cache-4096-ks13
```

This produces `build/ALF-emulator-smoke-adf-cache.adf` and writes report JSON,
console transcript and framebuffer captures below the selected output directory.
The official `build/ALF.adf` is not overwritten by this build mode. The normal
emulator/official workflows retain their existing defaults.

## What this establishes and what remains

Prepared records can be read from real ADF sectors with maintainable C/OS I/O,
fit at maximum capacity and drive the complete native UI. They still cross the
ordinary floppy transport: raw I/O alone costs about 16.3 seconds. CRC and bounded
record checks add about 10.9 seconds in this conservative plain-C baseline.

The automatic source-ID/USB freshness check and seek, first boot executable/UI
startup, cache writes and refresh parsing are not included. Do not equate 28.797
seconds with power-on time or a finished cache implementation. This max-size
synthetic emulator result also differs in workload and platform from the
3,145-game physical 49.76-second run; it is not a measured like-for-like speedup.

Before integrating automatic caching, examine compiler output and benchmark
maintainable C improvements to checksum/validation. Reading fewer prepared bytes
through a compact or packed representation is another candidate, with its own
CPU/memory cost. Preserve integrity and bounds checks and measure each change;
this result does not justify removing them or promising an instant menu. Actual
ADF write persistence and final loading speed still require the real Gotek.
