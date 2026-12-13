# Native launcher source

There is one official runtime and an emulator variant using the same UI. Build `ALF.adf` with `python3 tools/build_ui.py`; build `ALF-emulator.adf` with `--emulator`. The latter reads an illustrative fixture and shows simulated launches. See [emulator testing](../docs/emulator-testing.md) and the [first-tester guide](../docs/first-test-guide.md).

## Following the code

1. `boot/bootblock.S` reads the payload from sector one and relocates its HUNK segments. Failed reads have a bounded retry count.
2. `ui/start.S` passes the inherited trackdisk request to `ui/main.c`. The VBlank server signals the UI task for joystick polling.
3. `ui/main.c` opens the screen, loads the catalog, handles input and paints the library. `ui/splash.c` shares a Copper list between the loading scene and the 80-line header. While browsing, VBlank changes only the sky, stars and reflection colours. F10 detaches the list and F9 switches back to the loading scene. Emulator-only code supplies fixture data and optional smoke checkpoints.
4. `ui/model.c` maps filtered list positions to game IDs. ALL/FAVS and an alphabetical directory of distinct genres share this model in runtime and emulator builds. It uses 16-bit filter IDs, a bounded horizontal tab viewport and nearest-neighbor removal in FAVS. `src/alf_preferences.c` stores exact-path ON/OFF overrides in copy-on-write settings pages. `ui/favourites_worker.c` writes immutable snapshots in a low-priority Exec task with a private reply port; the UI alone applies completed snapshots. See the [feature guide](../docs/favourites-and-categories.md).
5. `flashfloppy/transport.c` owns the raw disk-controller handoff, Direct Access window and verified game selection. `flashfloppy/reboot.S` restarts only after the mount check passes.
6. `src/alf_mfm.c` bounds and validates raw IBM MFM fields; `asm/mfm_68000.S` scans sync/ID fields, checks ID CRC, fuses data extraction/CRC/copy and encodes whole commands. Portable C remains a test oracle. `src/alf_da.c` encodes SET_LBA/name commands and decodes status. Logical selection is distinct from mounted media.
7. `src/alf_fat32.c` follows a bounded FAT32 root/file chain through a sector-reader callback. `src/alf_catalog.c` drives the ALF3 grammar and streaming state; `asm/catalog_68000.S` handles bounded newline/field/numeric loops.
8. `src/alf_catalog_cache.c` owns identifier matching, bounded cache reads, one-shot recovery and two-bank verified saves. `flashfloppy/catalog_cache.c` connects that policy to the source transport; `flashfloppy/cache_disk.c` restricts ordinary KS1.3 trackdisk writes to reserved launcher sectors, pins disk changes and supplies Chip buffers. F9 and the startup mouse override force a refresh.
9. `tools/write_catalog.py` calls manifest/disk verification helpers in `tools/build_ui.py`. The build tool also packs the bootblock and executable into the final ADF.

## Memory and errors

Paula DMA and blitter buffers use Chip RAM. UI state and parsed records have fixed capacities, and parsing does not allocate memory. The UI stores one favourite byte per game so catalogs above 32 games remain safe. The renderer snapshots state after drawing and restores the list when dismissing a dialog.

A launch requires a successful probe, acknowledged command and matching disk fingerprints. After a failed switch, another relative selection is blocked until an A.L.F. disk is readable again. The restore dialog describes the Gotek action needed to recover.

Host regressions compile the portable production code with `python3 -m unittest discover -s tests -v`. Direct Access success, physical controls and real game compatibility still require an Amiga/Gotek. The former standalone hardware test programs have been removed; their results remain in the historical progress log.

## Loading measurements

`src/alf_profile.c` and `include/alf_profile.h` define the bounded exclusive
VBlank ledger and request counters. Transport and FAT scopes feed it; F10 in
the UI shows the last startup/launch report. Native codec differential/ABI
checks live under `tests/mfm_*` and are linked only into probe smoke builds.
See the [implementation and results](../docs/mfm-timing-results.md) for phase
boundaries, timing resolution, benchmark fixtures and hardware test steps.

The [completed scanner/parser report](../docs/scanner-parser-optimization.md)
describes the current implementation and comparison. `tests/catalog_reference.c`
is a frozen old ALF3 parser for differential tests; both parsers use the same
format. Test-only references and corpus data never enter the official ADF.

## Compressed USB catalog

`src/alf_packed.c` streams ALZ2 into the existing ALF3 grammar; `src/alf_lz4.c`
is the checked codec bridge/portable test path. `asm/lz4_68000.S` supplies the
native decrunch/copy/block-CRC loops. The runtime reads root `ALFCAT.BIN` only.
The host writes the source ID in the 64-byte header; the source callback can stop after a matching header. See the [current cache/ALZ2 format](../docs/identifier-based-adf-cache.md) and [historical compression report](../docs/compressed-catalog.md).

## Quick keyboard navigation

`model.c` provides bounded case-insensitive initial-letter cycling and filtered
random selection, both through the existing viewport. `main.c` requests raw events only, handles special keys directly and uses
console.device RawKeyConvert for keymapped text on KS1.3. It uses Space for saved favourites and
either Amiga key for a random selection. `ui/keyboard.c` observes modifier-only
presses before Intuition filters them, returns all events unchanged and leaves
selection changes to the UI task. `ui/keyboard_handler.S` is only its register
bridge. The [keyboard report](../docs/keyboard-navigation.md)
records repeat/chord/modal guards and small-fixture tests. No disk I/O is added
to the letter/random path.
