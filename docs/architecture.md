# Architecture

## Official runtime

`python3 tools/build_ui.py` builds `build/ALF.adf`, the only official launcher. It boots without Workbench, reads a bounded USB catalog through FlashFloppy Direct Access and renders the nine-row Afterglow library at 320×256. The desktop catalog tool validates real ADFs and emits ALZ2 compressed `ALFCAT.BIN`. Its decoded payload uses the ALF3 record grammar; the runtime accepts only the current compressed USB format.

The launcher reads two small versioned descriptors from reserved ADF sectors, then checks the host-generated source ID in the USB catalog header. A match stops the FAT stream after the header and loads prepared records through trackdisk; no whole-body CRC runs. A mismatch continues the same source transfer, validates/decrunches/parses it and saves to the inactive ADF bank with full readback before publishing the descriptor. Save failure preserves the usable in-memory list. F9 or holding the left mouse button at startup forces a refresh. The [compressed cache guide](compressed-adf-cache.md) describes the current ALFCACH3 layout and hardware timings. The [identifier policy](identifier-based-adf-cache.md) explains the integrity tradeoff.

The UI model owns filtered list positions and favourites. The renderer compares the current model with the last displayed state and redraws only changed rows, unless scrolling, filtering or closing a modal requires a list restore. Genre and year come from the catalog. Unknown metadata stays visible as placeholders. The UI builds 16-bit genre filters with an 8 KiB sorted index, a 16 KiB hash/rank table and a scrolling tab viewport; ALL/FAVS remain fixed. Favourites use separate stable-path overrides in reserved ADF settings pages. After idle input, a low-priority Exec task writes immutable snapshots through its own trackdisk request/reply port; UI completion preserves newer edits. Launch/F9 drain pending settings before DA ownership. See [settings layout and controls](favourites-and-categories.md).

`amiga/flashfloppy/transport.c` reads USB sectors at virtual cylinder 255, selects the game's relative folder/name and returns controller ownership to trackdisk. Command acknowledgement means queued selection, so the launcher also reads and verifies the actual mounted ADF before reboot. Failed switches require A.L.F. to be mounted again before another relative selection. The raw Direct Access transport does not write USB sectors. Cache writes use ordinary trackdisk operations limited to the mounted launcher ADF; but FlashFloppy may persist its current selection through its own normal configuration handling.

The firmware Load Startup patch provides an explicit return action; Ctrl–Amiga–Amiga then resets the Amiga. Keyboard-reset detection is not implemented. See the [boot and return guide](boot-and-return.md).

## Emulator support

`--emulator` uses the same parser, model and renderer with `emulator/catalog.txt` and a simulated launch dialog. `--smoke` adds scripted native input and live-bitplane debugger checkpoints. `--probe` uses the real runtime transport to verify expected no-Direct-Access failure on an ordinary emulated ADF. These switches require `--emulator` and are excluded from the official image.

There are no standalone hardware diagnostics, boot-marker target disks, embedded game catalogs or timing-screen builds. Portable host regression tests cover the production codecs, parser, FAT reader, model and packer; they are development checks, not additional Amiga products.

## Boundaries

The target remains PAL A500/68000 with 1 MB RAM, no HDD and a Gotek as DF0. The framebuffer uses 30,720 bytes. Small catalogs can cache row tiles in Chip RAM; larger catalogs draw directly. The catalog is bounded to 4,096 records and 512 KiB of input text. The FAT reader streams sectors into a bounded ALZ2 decoder. A 16 KiB raw buffer and a 16,464-byte packed buffer feed the 128-byte line parser after CRC validation. The runtime keeps parsed records without a full expanded-text buffer. IDs and list positions are 16-bit. Cursor redraw snapshots only visible rows, so its work does not grow with catalog size. Shift+Up/Down pages through the list; the scrollbar retains a visible minimum thumb. No game disk images, ROMs or game artwork is compiled into the official launcher.

## Loading splash

`amiga/ui/splash.c` attaches an Intuition-compatible user Copper list during startup. The existing VBlank server calls a bounded animation tick before signalling the UI task. The tick updates only pre-bound Copper MOVE values and the eight-row greetings strip; it calls no OS functions, allocates nothing and does not start DMA. It continues while the task performs synchronous Direct Access/FAT reads. Task-context callbacks update the actual opening/reading/preparing labels.

At the transition to the library the launcher detaches the splash Copper list and frees its scroller buffers. A separate list animates the 80-line library header and restores the normal palette before the category tabs. Allocation/binding failure leaves a static splash and does not prevent loading. A held splash and simulated read duration exist only in the emulator build. Starter ZIPs are rebuilt only when a release is requested.

Splash colour frames and scroller bit alignments are prepared once in task context using about 30 KiB of temporary public memory. The IRQ copies prepared data and avoids redundant 25 Hz colour updates while retaining the 50 Hz scroller. Those temporary buffers are freed on exit. Seek pacing uses the hardware-tested VHPOSR word read and counts 65 observed scanline transitions. Interrupt work may lengthen a wait; it cannot shorten it by crediting unobserved lines. Keep the IRQ inexpensive instead of relaxing drive timing. The experimental combined-register elapsed-line wait was withdrawn after a real Gotek failure. Disk CRC-32 uses a 1 KiB table with the same polynomial and output as the catalog generator.

## Desktop library import

`tools/import_library.py` scans an existing collection and writes a private plan and JSON manifest. It selects one complete filename-tagged disk set per title, with matching release/language fields and a checksum-valid first disk. Alternate releases, unsupported image sizes and unavailable titles remain in the report. Filename inference does not establish A500 compatibility. An optional host alias tree validates the plan through the ordinary catalog generator before USB copies are made.

The installer copies game content into short game folders under `ALF/` using readable names such as `D1 Full Game Name.adf`, verifies SHA-256, journals each copy and never renames originals. Space preflight includes allocation units, one directory per game and a reserve. Native `folder-sort = small` permits large-directory fallback while sorting each small game folder; `always` may expose only the prefix that fits the firmware sorting arena. `ALF/ALF.ADF` reads root `ALFCAT.BIN`; no collection-specific launcher build is required.

The two runtime fingerprints verify mounted disk content. The host generator compares second-sector CRCs only against media sharing cylinder-zero CRC. SHA-256-identical external boot disks are valid content equivalents; duplicate boot/data disks within a declared set remain rejected. This does not independently prove the selected folder identity. Compact host sector-CRC caches avoid rereading common boot-cylinder groups for each catalog entry.

The copy installer validates the AppleDouble header before discarding sidecars of newly created destination files/folders. It preserves source files and source metadata. Copies use buffered writes with SHA verification; safe eject is the final device-flush boundary. This avoids forcing a device flush for every 880 KiB image.

## Quick keyboard browsing

The RAWKEY-only window retains KS1.3 special keys; ROM RawKeyConvert supplies
keymapped text for matching title initials inside the active filtered list.
Mixed RAWKEY/VANILLAKEY fallback is V36-only and is not used.
Space uses the existing saved-favourite action; Enter remains launch. Standalone
Amiga modifier events are observed before Intuition filters them, without
consuming any OS event. Only UI context applies the pending random selection.
The model retains 16-bit IDs and visible-row redraw; no extra per-key I/O or
allocation is introduced. See [keyboard behavior and input ABI](keyboard-navigation.md).
