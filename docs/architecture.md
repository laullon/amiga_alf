# Architecture

## Official runtime

`python3 tools/build_ui.py` builds `build/ALF.adf`, the only official launcher. It boots without Workbench, reads a bounded USB catalog through FlashFloppy Direct Access and renders the original 320×256 library UI. The desktop catalog tool validates real ADFs and emits ALF3 metadata and fingerprints. ALF2 remains readable; ALF1 is parsed for diagnostics but cannot launch without a new fingerprint.

The UI model owns filtered list positions and favourites. The renderer compares the current model with the last displayed state and redraws only changed rows, unless scrolling, filtering or closing a modal requires a list restore. Genre and year come from the catalog. Unknown metadata stays visible as placeholders. Favourites are session state; they are not written to USB.

`amiga/flashfloppy/transport.c` reads USB sectors at virtual cylinder 255, selects the game's relative folder/name and returns controller ownership to trackdisk. Command acknowledgement means queued selection, so the launcher also reads and verifies the actual mounted ADF before reboot. Failed switches require A.L.F. to be mounted again before another relative selection. The transport does not write USB sectors, but FlashFloppy may persist its current selection through its own normal configuration handling.

The firmware Load Startup patch provides an explicit return action; Ctrl–Amiga–Amiga then resets the Amiga. Keyboard-reset detection is not implemented. See the [boot and return guide](boot-and-return.md).

## Emulator support

`--emulator` uses the same parser, model and renderer with `emulator/catalog.txt` and a simulated launch dialog. `--smoke` adds scripted native input and live-bitplane debugger checkpoints. `--probe` uses the real runtime transport to verify expected no-Direct-Access failure on an ordinary emulated ADF. These switches require `--emulator` and are excluded from the official image.

There are no standalone hardware diagnostics, boot-marker target disks, embedded game catalogs or timing-screen builds. Portable host regression tests cover the production codecs, parser, FAT reader, model and packer; they are development checks, not additional Amiga products.

## Boundaries

The target remains PAL A500/68000 with 1 MB RAM, no HDD and a Gotek as DF0. The framebuffer uses 30,720 bytes. Small catalogs can cache row tiles in Chip RAM; larger catalogs draw directly. The catalog is bounded to 64 records and 8 KiB. No game data, ROMs or artwork is compiled into the official launcher.
