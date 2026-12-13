# Phase-zero research log

Inspection date: 2026-12-08. Read-only shallow clones downloaded successfully after the restricted network could not resolve GitHub. No upstream mutations. Local clones are ignored, not embedded dependencies. Revisions identify what was inspected, not a claim that these are release versions.

## Source register

F = https://github.com/keirf/flashfloppy at `469781f68982f5d96c259f23b8869cd0776816cd`.
S = https://github.com/keirf/flashfloppy-hxc-file-selector at `f7d540627eba90dba1e02778dbfdc372c70fe614`.

- [F Direct Access implementation](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/image/da.c): `da_seek_track`, `da_read_track`, `process_wdata`.
- [F packed protocol structures](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/inc/da.h).
- [F main state/configuration](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/main.c): `cfg_init`, `set_slot_name`, dirty-slot processing.
- [F configuration example](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/examples/FF.CFG).
- [F Gotek floppy signal setup](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/gotek/floppy.c).
- [F Quick Disk signal setup](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/gotek/quickdisk.c).
- [S media bridge](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/media_access.c): `setlbabase`, `media_access_init`, `media_read`, `media_write`.
- [S command structure](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/hxcfeda.h).
- [S Amiga floppy code](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/amiga.c): cylinder-255 access.
- [S reboot](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/reboot.S).
- [S bootblock](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/adf/bootblock.S).
- [S build](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/Makefile), [S README](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/README.md).
- [Navigation documentation](https://github.com/keirf/flashfloppy/wiki/Image-Navigation-Modes), [initial setup](https://github.com/keirf/flashfloppy/wiki/Initial-Setup), consulted via web 2026-12-08; wiki pages are mutable, unlike pinned code above.

## Verified in inspected source (not hardware validated)

1. DA uses `HxCFEDA` plus NUL, 512-byte sectors, status/commands at sector zero. MFM DA cylinder is 255; default data-sector count is eight, plus status. `max-cyl=255` is documented as necessary for selector access. This is special MFM transport, not ordinary Amiga filesystem file I/O.
2. Commands implemented in `process_wdata`: NOP (0), SET_LBA (1), SET_CYL (2), SELECT_IMAGE (4), SELECT_NAME (10). SET_RPM (3) is defined but has no switch handler in the inspected implementation. Do not equate a constant with a capability.
3. Slot index and LBA command parameters are decoded little endian. The command header is eight signature bytes, one command byte, parameters. DA code checks MFM/FM CRC; the host encoder supplies payload only, without framing or CRC. Do not assume the selector header's trailing `cmd_checksum` is an additional FF payload requirement.
4. Data sectors read USB LBAs. Writes require prior LBA setup and an LBA inside the FAT volume. The selector attaches a FAT library to this media bridge. Therefore a firmware metadata RPC is not necessarily needed. Raw sector writes still require careful filesystem/cache coordination.
5. Slot command checks `set_slot_nr` and reports success/error. Name selection marks a pending name and initially reports success; the main loop later calls `update_slot_by_name`. Immediate command success is not proof of completed mount. Exact name/path semantics and completion criteria remain to be traced.
6. `cfg_init` probes HXCSDFE.CFG, applies HxC startup slot-zero/eject flags, and probes root AUTOBOOT.HFE. Without that image slot zero is a dummy. Native mode separately uses IMAGE_A.CFG and INIT_A.CFG startup behavior. FF.CFG documents last/static/init. These are firmware/media initialization policies, not evidence of Amiga warm-reset detection.
7. Navigation docs describe HxC selector assignment, slot cycling and both buttons returning to slot zero. They warn assignments depend on physical filesystem location. This supports a manual fallback; it does not prove a new game's entire session list can be safely created yet. Rotary/button mappings on this user's hardware remain unknown.
8. Reboot assembly uses Exec ColdReboot for version >=36 and a supervisor/ROM RESET path for older Exec. The bootblock allocates chip memory and loads a payload. This establishes existing implementation, not measured KS1.3 compatibility or boot priority.
9. Shugart signal setup lists direction, step, select, write gate, side and motor inputs, without a dedicated Amiga system-reset input. Quick Disk contains a RESET pin path for its different interface: it must not be mistaken for Amiga reset support.

## Hypotheses and unresolved questions

H1. A custom native launcher can reuse stock DA/FAT and HxC slots. Strong source basis; build and hardware interoperability untested.
H2. A game-scoped slot list can preserve expected physical disk swapping. Needs config format, atomicity, slot-count and persistence investigation.
H3. Floppy activity after reboot is distinguishable from ordinary game behavior. Unverified; no reliable detector found in inspected paths. Absence of a reset input does not establish a proof that all software-only schemes are impossible.
H4. Automatic menu boot after full power cycle is feasible with stock startup settings. Candidate; power wiring, installed version and configuration unknown.
H5. With no HDD, the internal drive will boot the launcher under KS1.3. Expected but boot ordering/priority has not been verified from authoritative Amiga documentation. Firmware image order and host boot-device priority are different layers.

## Environment and next experiments

Python 3 and arm-none-eabi-gcc found. m68k-amigaos-gcc and fs-uae not found on PATH. Native selector build not attempted: missing compiler, plus Linux x86-64 image packer portability gap. ARM compiler presence does not identify a safe firmware target. No ROM available/required for host tests.

Next: pin an isolated native toolchain and portable ADF packer; trace slot writes and mount completion; consult authoritative KS1.3 boot documentation; design reset captures comparing launcher reboot, keyboard reset, retained-power reset, complete power cycle and normal game disk activity. Only then request exact board/firmware and hardware observations when needed. No need to block documentation or host experiments on those answers.

## Follow-up — DA exit, HxC layouts and build feasibility (2026-12-08)

Additional pinned sources: [F HxC structures](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/inc/hxc.h), [F floppy read path](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/floppy.c#L470), [F image-mode transition](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/image/image.c#L338), [S config writer](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/config_file.c#L350), [S reboot sequence](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/fectrl.c#L306), [F ffemu limitations](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/ffemu/README.md).

Verified source findings:

- Leaving DA causes `image_setup_track` to request exit from floppy processing. Main processes dirty slot requests and reloads HxC configuration on the no-button exit path. Numeric command acknowledgement is a logical selection; it is not completed mount acknowledgement. See the [launch sequence](launch-sequence.md) for separate existing-slot and rewritten-session routes.
- HxC v2 header fields at offset 64 describe map sector, slot capacity, record sector, drive count and current slot. Records are 64 bytes per drive, with type/attributes/first cluster/size/name. The bitmap uses most-significant bit first and firmware forces slot zero available. The actual firmware map holds 1000 slots, although command indices are 16-bit. The inspector intentionally supports only v2 non-indexed tables, 1..1000 slots and one/two drive records; this is its bounded scope, not a claim about all HxC variants.
- Name selection scans names using prefix comparisons within current-directory or existing-slot context. It is not a general absolute-path mount mechanism. Avoid it for the first native spike.
- The selector v2 writer updates record sectors, map and header separately. No atomic power-loss guarantee was established. A.L.F. does not implement config writes yet.
- Upstream ffemu compiles firmware UI paths on the host, but its README explicitly says floppy data does not flow. It cannot replace a DA-capable integration environment. Its documented host platforms are Linux and Windows; no macOS build was attempted.

Boot documentation consulted: [AmigaOS Expansion Library — Events at BOOT Time](https://wiki.amigaos.net/wiki/Expansion_Library#Events_At_BOOT_Time), accessed 2026-12-08. It describes priority-ordered BootNodes, an internal-floppy boot path, and the insert-disk fallback when neither a boot disk nor ROM bootable device is present. This supports the proposed DF0/no-HDD route in general. It does not settle exact KS1.3 priority semantics or prove compatibility of our future image; the page contains mixed-version material and compatibility notices. That roadmap gate remains open.

Toolchain discovery: a Docker client is installed, but an approved daemon check reports it is not running. No compiler was found in the checked VS Code extension paths. A host C compiler is available and runs the new transport-independent codec tests. No daemon started or system packages installed. Candidate cross-toolchain sources found for later review: [AmigaPorts compiler project](https://github.com/AmigaPorts/m68k-amigaos-gcc/releases) and [adtools build scripts](https://github.com/adtools/amigaos-cross-toolchain). Neither was downloaded, pinned or validated in this increment.

Implementation: read-only bounded HxC inspector plus portable C99 DA payload codec; fixed vectors, invalid inputs and unaligned buffers checked on host. All 12 unit tests pass; C codec passes AddressSanitizer and UndefinedBehaviorSanitizer. These findings do not establish m68k buildability, wire compatibility, mount readiness or reset detection.

## Native UI build and emulator validation — 2026-12-08

The first bootable UI now exists; see [build/test evidence](ui-prototype.md) and ADR 0005. The earlier missing-cross-compiler blocker is resolved with a checksum-pinned local AmigaPorts release. The full reference selector build has not been reproduced and is no longer a prerequisite for UI work. A new Python packer avoids the reference Linux-only image utility.

Read-only FS-UAE source reference: version v3.2.35, commit `4ae7ddaec50b567ed80d71ffbff067cb58e945a3`. Reviewed `src/uaelib.cpp` (stack-argument diagnostic command 15), `src/expansion.cpp`/`src/cfgfile.cpp` (explicit full UAE diagnostic boot ROM), `src/debug.cpp` (memory-save console command), and `src/od-fs/stubs.cpp` (unavailable startup-debug/screenshot paths). No emulator source changes. The test-specific guest hook and host console runner obtain framebuffer evidence without OS capture/input privileges. Normal UI output excludes the hook.

AROS ROM execution has verified native rendering and scripted adapter/state transitions, not Kickstart 1.3 compatibility or actual 1 MB minimum RAM. The extra AROS memory mappings and synthetic sample library are explicitly recorded. No Gotek transport, firmware flash or automatic-reset detector was introduced.

## 2026-12-09 — Read-only transport proof

Checked the Commodore Amiga disk resource and floppy register contracts, selector seek direction and timing, and tagged v3.44 DA framing. The exact upstream links, verification results and physical test gates are recorded in the [Gotek hardware instructions](gotek-test.md). The user subsequently reported a pass on the STM32F105 with FlashFloppy 3.28, current slot 7 and 8 data sectors. Hardware operation on v3.44 remains untested.

## 2026-12-09 — Startup versus keyboard reset

Checked the exact installed firmware release, FlashFloppy v3.44 at `830edcda740a1582d3dc76e0ee774b71ad400053`. `cfg_init` reads config files from `FF/` if present and otherwise the root. Native static startup copies `INIT_A.CFG` into `IMAGE_A.CFG` and resolves the image from the root, while the named Direct Access switch searches the active directory. Stock `eject_menu` can exit into the selector or reinsert the selected disk. It has no item for the static startup image. [Startup and selector implementation](https://github.com/keirf/flashfloppy/blob/v3.44/src/main.c#L1361-L1538) · [Named selection](https://github.com/keirf/flashfloppy/blob/v3.44/src/main.c#L828-L855) · [Stock eject menu](https://github.com/keirf/flashfloppy/blob/v3.44/src/main.c#L2446-L2602)

The Gotek's floppy input paths do not expose a system-reset event. Commodore documents that Exec can retain selected RAM-resident modules across a reset, but that mechanism assumes the relevant memory and Exec state survive. We have no evidence that arbitrary game boot loaders preserve them. The firmware shortcut uses a user action rather than an inferred reset. The [hardware test guide](boot-and-return.md) keeps the power-on, explicit warm return, and automatic return checks distinct. [FlashFloppy Gotek floppy input code](https://github.com/keirf/flashfloppy/blob/v3.44/src/gotek/floppy.c) · [Commodore ROM Kernel Reference Manual 1.3](https://erikarn.github.io/amiga/docs/Amiga_ROM_Kernel_Reference_Manual_v1.3.pdf#page=63)

## 2026-12-10 — Seek timing regression investigation

The performance build passed the emulator's aggregate pacing test but the user reported “FlashFloppy did not reply” on the real Gotek. Exact failure stage and physical STEP intervals were not captured. Restored the previously working VHPOSR word-transition wait and retained only the separately measured splash/CRC optimizations.

Sources consulted: Commodore, [Amiga Hardware Reference Manual, Beam Position Detection, section 7.4](https://www.ikod.se/wp-content/uploads/2020/08/Amiga_Hardware_Reference_Manual_3rd_Edition.pdf#page=230), and Motorola, [M68000 User’s Manual, section 5.1.1, 16-bit read cycle](https://www.alldatasheet.com/html-pdf/547563/FREESCALE/MC68000/23118/47/MC68000.html), accessed 2026-12-10. The Amiga manual locates V8 in VPOSR and V7–V0 in VHPOSR and permits paired longword access. The Motorola manual describes a bus read transferring one or two bytes. Neither cited passage establishes that the two Amiga registers are latched together. A rollover between component reads is therefore a failure hypothesis; the manual's permission to read the pair is not proof of an atomic beam snapshot. No claim is made that this possibility has been observed on the user's hardware.

## 2026-12-10 — Full-library directory sorting

Fetched tag v3.44 read-only into the local research clone (commit `830edcda740a1582d3dc76e0ee774b71ad400053`), without changing its checkout or upstream repository. Inspected [native_read_and_sort_dir and update_slot_by_name](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/main.c#L780-L868), plus the `folder-sort` parser. When the sort arena fills, `always` completes using the collected prefix; `small` clears the sorted map and falls back to native directory enumeration. This supports choosing `small` for a library containing thousands of per-game folders while allowing each small disk set to remain sorted. This is verified in the installed version's source, not a physical large-directory selection pass.

In the same pinned v3.44 source, `cfg.slot_nr` and `cfg.max_slot_nr` are 16-bit. `slot_valid` applies the finite slot bitmap only in HxC mode; native mode accepts indices through the enumerated maximum. `native_get_slot_map(FALSE)` counts the full unsorted directory after `small` falls back. This distinguishes the native collection path from the earlier 1,000-slot HxC map limit.

## 2026-12-10 — Catalog compression feasibility

Benchmarked a bounded chunked compression prototype on the actual catalog. The [performance investigation](catalog-loading-performance.md) records the data, native timings and limits. Consulted the upstream LZ4 block specification, locally installed LZ4 1.10.0, and a read-only tinf checkout pinned at `57ffa1f1d5e3dde19011b2127bd26d01689b694b`. Tinf's tiny C DEFLATE decoder saved more bytes but consumed much more CPU in this experiment; LZ4 was the useful tested candidate. This comparison does not cover every Amiga assembly decruncher. No compressed catalog reader was added to the official runtime, and no new hardware loading time is claimed.

## 2026-12-10 — Compressed startup and remaining costs

The user's F10 photos now report 49.76 seconds, 14 verified blocks and expected
224,021 expanded / 126,977 compressed bytes. Recorded all phases/counters in the
[hardware result](hardware-results/2026-12-10-compressed-startup.json) and reconciled
the [64.46-second comparison](compressed-catalog.md#real-amiga-result-4976-seconds).
Capture cost remains 22.02 seconds; no retry or decode failures are recorded.

Inspected the current MFM/CRC assembly and pinned FlashFloppy v3.44
[`da.c`](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/image/da.c).
Verified `SET_LBA` accepts explicit `param[5]` data-sector count; ALF currently
uses the default eight. A larger window also enlarges the encoded track and
cannot reuse the current capture bound unchanged. Kept source support separate
from untested ALF integration and hardware interoperability.

Ran host-only size experiments on explicitly serialized fixed records and
column-organized fields with production Python compression and installed
liblz4 1.10.0 HC level 12. Decoded every block, compared reconstructed records
and matched the prior native populated-record CRC. Columns packed to 91,531
bytes with existing 16 KiB settings versus 126,977 currently. They still need a
bounded native loader and complete pipeline timing. The [analysis](compression-followup-analysis.md)
and [size record](research-results/2026-12-10-catalog-layout-size.json) preserve
method, bounds, alternatives and next validation gates. No production format,
source, ADF, USB or starter ZIP change resulted from this investigation.

## 2026-12-10 — Boot-ADF catalog cache feasibility

The user proposed saving prepared records in the boot ADF and using checksums
to rebuild only after catalog changes. Inspected the raw image builder/boot
loader, current mounted-image verification, record representation and exact
v3.44 `adf_write_track`/`write_batch` source through `git show v3.44`. Consulted
the published trackdisk CMD_READ, CMD_WRITE and CMD_UPDATE autodocs, including
pre-V36 Chip-buffer requirements and buffered-write semantics.

The existing 880 KiB artifact has 853 KiB of unused tail. Two explicit maximum
4,096-record copies plus 1 KiB header allowances fit. A cached boot still needs
to read prepared data; automatic external freshness detection still needs a
short DA/FAT transaction unless a different desktop preparation contract is
adopted. The current source container lacks a whole-catalog ID in its header.
Recorded the [proposal](adf-catalog-cache-proposal.md), source links, header/ID
requirements, C/trackdisk approach, bounded double-copy update and native/physical
validation gates. This is proposed architecture, not implemented cache support.

## 2026-12-10 — C-only cache checks

Inspected the compiler output of the byte-wise CRC and indexed record checks.
Implemented [portable C cache helpers](../amiga/src/alf_cache_checks.c) with
four-byte CRC contributions, generated advance tables and bounded countdown
field validation. Kept shared disk CRC/assembly consumers unchanged. Scoped O2
to the new CPU helper unit and retained driver/wait flags and all acceptance rules.

The [follow-up benchmark](adf-cache-c-optimization.md) records three identical
24.741696-second runs against 28.797120 seconds, exact byte identity, CPU-phase
savings and memory placement. Independent zlib/bitwise/frozen-validator checks,
Os/O2/ASan/UBSan tests and actual-image rejection cases preserve semantics.
34 host tests and 1,123 independent native cases per sample passed. Source IDs,
writes and hardware persistence remain outside the experiment; no external
source, firmware or library changes were required.

## 2026-12-10 — Source-ID cache policy and persistence checks

Accepted the user's no-body-CRC normal-boot policy. Implemented
[ADR 0012](adr/0012-identifier-based-adf-cache.md) in C, with a host SHA-256 source
label in ALZ2, bounded prefix-stop and ordinary trackdisk two-bank saves. Read
KS1.3 IOExtTD definitions and the CMD_WRITE/CMD_UPDATE documentation; flush and
invalidate precede readback. These interfaces and upstream ADF write support
do not establish physical power-loss durability.

The [report](identifier-based-adf-cache.md) and [evidence](research-results/2026-12-10-identifier-cache.json)
record 37 passing host tests, three 20.675776-second native cache segments,
actual emulator save/readback and a separate-process 20.775616-second reload
from the newly committed bank. The host independently compares every loaded
byte; the guest does no body CRC. Ordinary F9 and the full 3,145-game ALZ2/native
probe pass. Exact source/artifact hashes and previous strict-CRC results are
preserved. Real Gotek freshness-query overhead, persistence and complete startup
remain hypotheses until hardware tests. No USB/firmware/game changes or new
KS2.04/AROS tests; the starter ZIP is unchanged.

## 2026-12-10 — Favourite settings without blocking the UI

Implemented [ADR 0013](adr/0013-favourites-and-scrolling-categories.md). Read the
[Exec AddTask contract](https://d0.se/autodocs/exec.library/AddTask), initialized
the task stack/memory list and private reply port explicitly, and used only
Exec/trackdisk services. A 4.25-second blocking save prototype was replaced by
an immutable-snapshot worker; host checks cover newer edits arriving during I/O.
Final native tests also drain an in-flight writer despite a separate settings
error before DA handoff. No claim of physical power-loss durability is made.

The [report](favourites-and-categories.md) and
[evidence](research-results/2026-12-10-favourites-categories.json) preserve 38 host
tests, native five/300-category cases, exact settings-region persistence, fresh
process override loading and F9. The 4,096-game check found and removed a full-game
sorting regression by deduplicating genres first. It records 23.520128 s for
the expanded UI cache segment, 31.744 ms selection, final memory and DMA headroom.
Background-save contention is measured separately (63.296 ms small / 134.720 ms
large maximum moves). User preference is now routine eight-game emulator checks;
large boundaries stay in fast host tests unless needed for a specific change.
Hardware is unavailable; USB/firmware/games and existing starter ZIP are unchanged.

## 2026-12-10 — Verify keyboard delivery through KS1.3 input.device

Consulted the [Intuition keyboard contract](https://wiki.amigaos.net/wiki/Intuition_Keyboard)
and [RawKeyConvert interface](https://d0.se/autodocs/console.device/RawKeyConvert).
Selected Intuition's mapped VANILLAKEY plus raw special-key events to avoid a
QWERTY table or additional console/keymap conversion dependency. Direct handler
checks were insufficient: actual guest IND_WRITEEVENT tests delivered mapped
L/Space but not standalone Amiga modifiers to the window.

The [IND_ADDHANDLER contract](https://d0.se/autodocs/input.device/IND_ADDHANDLER)
defines the A0/A1 input and D0 event-chain result. Added a documented register
bridge and allocation-free C observer that returns all events unchanged before
Intuition. Sequence counting is single-writer, with UI-only selection changes.
Final actual input-chain mask is 0x0F (all four checks) and 29 native keyboard checks pass on the
eight-game KS1.3 fixture. All 38 host checks, including high IDs, pass. The
[report](keyboard-navigation.md) and [evidence](research-results/2026-12-10-keyboard-navigation.json)
record exact sources/builds, guards, saved-favourite regression and limits.
No large emulator run or hardware write; physical host/Amiga keys remain separate.

## 2026-12-10 — RAWKEY/VANILLAKEY mixed mode is V36-only

A real guest input.device probe reproduced the user's cursor-key failure:
0/6 arrow and Shift-arrow events reached the mixed-mode KS1.3 window. The
[ModifyIDCMP autodoc](https://d0.se/autodocs/intuition.library/ModifyIDCMP) explicitly
marks raw special-key fallback with VANILLAKEY as new in V36. The earlier direct
raw-handler tests could not detect dropped Intuition messages, and the previous
input-chain test covered only printable/modifier keys.

Replaced the input mode with RAWKEY and KS1.3
[RawKeyConvert](https://d0.se/autodocs/console.device/RawKeyConvert). All six cursor
cases now arrive, letters/Space convert through the ROM and both Amiga observers
still pass. The [evidence](research-results/2026-12-10-ks13-cursor-fix.json) records
all ten delivery cases, 30 native assertions, 38 host tests and exact builds.
Read the FS-UAE capture/full-keyboard options and corrected the local interactive
runner separately. Host input confirmation remains distinct from guest delivery.

## 2026-12-11 — Readable physical disk names

Re-read ALF's actual folder-selection branch in `amiga/flashfloppy/transport.c`:
folder targets use `target->folder`; `target->name` is only used without a folder.
Boot verification uses the existing content fingerprints. A short stable boot
key can therefore remain in ALF3 and the 74-byte cache record while physical
filenames become `D1 Full Game Name.adf`. It is not a FAT short alias.

Downloaded and inspected the exact v3.44 files at
`830edcda740a1582d3dc76e0ee774b71ad400053`, independently of the newer initial
research checkout. [FatFs configuration](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/fatfs/ffconf.h#L112)
enables LFN with 255-character buffers. The
[native selector](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/main.c#L722)
uses full `fname` values and sorts the full names case-insensitively. Unlike the
newer checkout's comparator, v3.44 does not separate basename and extension.
The shared numbered prefix keeps ordering correct in either implementation.

Local source SHA-256 checksums:

| v3.44 file | SHA-256 |
| --- | --- |
| `src/fatfs/ffconf.h` | `bb11abb558b535881c2318b4f2d992132a1a217d1db9e70555fedd42cba90a07` |
| `src/main.c` | `7317b7bb55827a4c1dc6886a5e8358bb181140667ac31a5d4bb1dddfa67a6051` |
| `src/image/da.c` | `539564cf3d2f2c60ea058c2cc0c75839741b811366d22d1968ceccf1caf50da6` |

Verified in host tests: logical record stability, long-name order, FAT-invalid
characters/case collisions, root-launch restriction, rename conflict preflight,
intent recovery and rollback. Optional Python-only prefill matches production C
parsing and C cache loading for 4,096 records; the actual 3,145-game prefill was
also compared record-for-record with the C parser. No large emulator run, ROM
publication, firmware change or starter ZIP rebuild. Physical long-name mounting,
multidisk operation and this prefilled ADF's startup remain hypotheses to confirm
on the user's Amiga. See [ADR 0016](adr/0016-readable-disk-names.md).

## 2026-12-11 — Bulk genre metadata and cached startup baseline

The full imported catalog contained no meaningful genres. Selected metadata-only
facts from [GameBase Amiga](https://gbamiga.elowar.com/) and the
[WHDLoad Database](https://github.com/MrV2K/WHDLoad-Database). The GameBase site used
a self-signed certificate; a local metadata retrieval accepted it explicitly.
Downloaded files were treated as data, and only MDB tables were extracted. No
per-game scraping service, credentials or downloaded executable was used.
The [genre report](catalog-genres.md) records content hashes, matching rules,
2,901 matches, 244 unresolved entries and the successful second USB deployment.

The user's approximately 30-second loading report is an initial physical baseline;
no exact F10 phase measurements were provided. A host-only size probe suggests
compressed prepared records are worth benchmarking (109,102 versus 232,730 bytes).
This establishes a byte saving, not a native timing result. No cache format or
accepted integrity policy changed in the genre update.

## 2026-12-13 — Native compressed ADF result

The user authorized the compressed-cache trial after comparing physical USB/ADF
results. Implemented ALFCACH3 while retaining the current record/source/pref formats
and integrity policy. The controlled same-program/metadata/favourites KS1.3 pair
measured 23.375 s raw and 19.024 s compressed; decrunch cost 2.229 s. Stored body
fell from 232,960 to 112,640 bytes. The earlier 109,102-byte host probe used a
different container; sector padding in the deployed block layout explains the
larger 112,640-byte stored body.

The C writer produced a compatible 124,416-byte stream with its smaller match
search. Native save and fresh-process reload pass, as do the ordinary eight-game
UI tests and 53 host tests. These establish correctness and an emulator speedup;
physical Gotek startup time remains unmeasured. The verified ADF was deployed on
the subsequently connected USB with its current favourites preserved, and safe
eject succeeded. [Full evidence and limits](compressed-adf-cache.md).

## 2026-12-13 — Physical compressed ADF follow-up

Both F10 photographs report saved-library startup, totaling 25.20 seconds.
The 20 phases reconcile exactly to 1,260 nominal ticks. Relative to the preceding
28.96-second raw run, ordinary ADF reads save 5.94 seconds and LZ4 costs 2.28
seconds; total saving is 3.76 seconds / 13.0%. The 2.28-second decrunch is close
to the native KS1.3 fixture's 2.229 seconds, while its 19.024-second startup
excludes real Gotek identifier/drive work. Do not compare those whole-run totals
as equivalent scopes or treat either single run as a repeatability measurement.

Transport counters show five requests, four new windows, one captured-window
hit and zero recorded failures/retries/timeouts. Only 512 USB source bytes were
consumed, with no parser/source-block processing. ADF cache bytes are outside
those transport counters. The 5.88-second model/setup phase remains an unresolved
optimization target: favourite lookups are plausible, not measured individually.
[Evidence, full ledger, interpretation and next scope split](hardware-results/2026-12-13-compressed-adf-timing.md).
Original photo hashes are recorded; no photographs, ROMs or game collection were
added to the repository. No runtime or device writes were made for this update.
