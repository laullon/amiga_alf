# Architecture

## Official runtime

`python3 tools/build_ui.py` builds `build/ALF.adf`, the only official launcher. It boots without Workbench, reads a bounded USB catalog through FlashFloppy Direct Access and renders the original 320×256 library UI. The desktop catalog tool validates real ADFs and emits ALF3 metadata and fingerprints. ALF3 is the only supported catalog format.

The UI model owns filtered list positions and favourites. The renderer compares the current model with the last displayed state and redraws only changed rows, unless scrolling, filtering or closing a modal requires a list restore. Genre and year come from the catalog. Unknown metadata stays visible as placeholders. Favourites are session state; they are not written to USB.

`amiga/flashfloppy/transport.c` reads USB sectors at virtual cylinder 255, selects the game's relative folder/name and returns controller ownership to trackdisk. Command acknowledgement means queued selection, so the launcher also reads and verifies the actual mounted ADF before reboot. Failed switches require A.L.F. to be mounted again before another relative selection. The transport does not write USB sectors, but FlashFloppy may persist its current selection through its own normal configuration handling.

The firmware Load Startup patch provides an explicit return action; Ctrl–Amiga–Amiga then resets the Amiga. Keyboard-reset detection is not implemented. See the [boot and return guide](boot-and-return.md).

## Emulator support

`--emulator` uses the same parser, model and renderer with `emulator/catalog.txt` and a simulated launch dialog. `--smoke` adds scripted native input and live-bitplane debugger checkpoints. `--probe` uses the real runtime transport to verify expected no-Direct-Access failure on an ordinary emulated ADF. These switches require `--emulator` and are excluded from the official image.

There are no standalone hardware diagnostics, boot-marker target disks, embedded game catalogs or timing-screen builds. Portable host regression tests cover the production codecs, parser, FAT reader, model and packer; they are development checks, not additional Amiga products.

## Boundaries

The target remains PAL A500/68000 with 1 MB RAM, no HDD and a Gotek as DF0. The framebuffer uses 30,720 bytes. Small catalogs can cache row tiles in Chip RAM; larger catalogs draw directly. The catalog is bounded to 64 records and 8 KiB. No game data, ROMs or artwork is compiled into the official launcher.

## Loading splash

`amiga/ui/splash.c` attaches an Intuition-compatible user Copper list during startup. The existing VBlank server calls a bounded animation tick before signalling the UI task. The tick updates only pre-bound Copper MOVE values and the eight-row greetings strip; it calls no OS functions, allocates nothing and does not start DMA. It continues while the task performs synchronous Direct Access/FAT reads. Task-context callbacks update the actual opening/reading/preparing labels.

Before the library is drawn, animation is disabled, the user Copper list is detached and merged out, temporary buffers are freed, and the normal palette is restored. Allocation/binding failure leaves a static splash and does not prevent loading. A held splash and simulated read duration exist only in the emulator build. Starter ZIPs are rebuilt only when a release is requested.

Splash colour frames and scroller bit alignments are prepared once in task context using about 30 KiB of temporary public memory. The IRQ copies prepared data and avoids redundant 25 Hz colour updates while retaining the 50 Hz scroller. Those temporary buffers are freed on exit. Seek pacing uses the hardware-tested VHPOSR word read and counts 65 observed scanline transitions. Interrupt work may lengthen a wait; it cannot shorten it by crediting unobserved lines. Keep the IRQ inexpensive instead of relaxing drive timing. The experimental combined-register elapsed-line wait was withdrawn after a real Gotek failure. Disk CRC-32 uses a 1 KiB table with the same polynomial and output as the catalog generator.
