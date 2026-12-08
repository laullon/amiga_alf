# First native UI prototype — 2026-12-08

## Delivered behavior

A native 68000 application boots from a raw 880 KiB ADF, opens its own 320×256 16-colour screen, and uses Kickstart/ROM system libraries without loading Workbench or mounting an HDD. The bootblock loads and relocates its HUNK executable. No DOS process or C runtime startup is used.

The prototype has an original pixel logo and procedural landscape preview, eight sample titles, six visible rows with scrolling, category tabs, in-memory favourites, empty-list handling and a visibly simulated selection dialog. Sample years, categories and disk counts are illustrative, not a verified game database. No game files or downloaded game artwork are present. State resets on reboot; there is no persistence or actual game boot.

Keyboard: up/down select; left/right filter; Enter/Space select; Enter/Escape dismiss; F favourite. Mouse: click row, category or PLAY. Joystick: port 2 directions/fire code is implemented; physical controller mapping and timing still require testing.

## Build and run

```sh
sh tools/bootstrap_toolchain.sh
python3 tools/build_ui.py
python3 tools/run_ui.py
```

The bootstrap is for macOS arm64. Other hosts can set `ALF_TOOLCHAIN` to a compatible installation. The build also uses a host C compiler to prepare the original illustrations. The runner defaults to a ROM in `.local/roms/kick34005.A500`. Use `--kickstart /path/to/rom` to select another Kickstart. The normal image is `build/ALF-UI.adf`; it contains no emulator probe or Gotek command transport. The raw disk has no user-browsable AmigaDOS filesystem, by design; do not treat it as a Workbench data disk.

Pinned compiler: [AmigaPorts v16.2-rc27](https://github.com/AmigaPorts/m68k-amigaos-gcc/releases/tag/v16.2-rc27), `m68k-amigaos-gcc-16.2-rc27-arm64-darwin.tar.xz`. SHA-256 `52e26c1d5162cc98557c93888742e828656258633d58d165dae357a88e204577`, checked against the GitHub release asset digest before extraction. Compiler identifies as AmigaDev 16.2-rc27 / 16.2.1b. Flags include `-m68000 -mcrt=nix13 -nostdlib`; only arithmetic helpers from libgcc are linked. The source interface uses classic OpenScreen/OpenWindow/graphics operations; using 1.3 headers is not itself proof of KS1.3 execution.

`build/ui-build.json` records payload/image sizes, hunk allocation size and SHA-256 for each local normal build. The screen bitplanes use 40,960 bytes of chip RAM. The sample preview and row caches use 52,224 and 28,160 bytes respectively, and the font bitmap adds 504 bytes. The latest normal build allocates 19,812 bytes for the executable hunks, including 11,965 bytes of packed preview data. These numbers exclude all OS/window/font/stack allocations and are not a total RAM benchmark.

## Commodore Kickstart 1.3 emulator validation

The supplied `kick34005.A500` is the 256 KiB Commodore Kickstart 1.3 rev 34.5 ROM. Its SHA-1 is `891e9a547772fe0c6c19b610baf8bc4ea7fcb785`, matching the [preferred A500 ROM documented by FS-UAE](https://fs-uae.net/docs/kickstart-roms/). The emulator reported CRC32 `C4F0F55F` and mapped 512 KiB chip RAM plus 512 KiB slow RAM. The A500/68000 booted from the launcher disk without Workbench or an HDD.

The scripted native checks passed for the menu, keyboard selection, simulated launch, empty favourites and mouse selection. The smoke image uses UAE's diagnostic ROM for frame capture and exercises the input adapters directly. Physical input delivery and the Amiga/Gotek remain separate checks.

![A.L.F. running with Kickstart 1.3](screenshots/alf-menu-ks13.png)

```sh
python3 tools/run_ui.py --kickstart /absolute/path/to/kick34005.A500
python3 tools/build_ui.py --smoke
python3 tools/smoke_ui.py --kickstart /absolute/path/to/kick34005.A500
```

Kickstart smoke captures go to `build/screenshots-<ROM stem>/` by default. `--output` sets a different directory. The command reads the ROM directly from its supplied path. The ROM stays outside the repository and generated disk.

## Library design pass

The revised 320×256 screen uses mint highlights for the active category and game, a six-row list with a scroll indicator, a larger preview and a persistent control legend. The preview shows original space, racing, ruins or arena illustrations alongside the sample year and disk count. The current game stays visible as the list scrolls. Toggling a favourite in the main list preserves the scroll position. Mouse targets share the same bounds as the drawn tabs, rows and Play button.

![Library with a space illustration](screenshots/alf-library.png)

[Scrolled library](screenshots/alf-library-scroll.png) · [Simulated launch dialog](screenshots/alf-library-launch.png)

The six-state capture on FS-UAE 3.2.35 used the local Commodore Kickstart 1.3 ROM, the 1 MB A500 configuration and the bundled sample catalog. It verified the menu, next selection, simulated launch, empty favourites, mouse selection and scrolling back upward with the list already scrolled. The viewport model also passed the host tests. Frame timing and physical input remain open.

## Compact typography and incremental repaint

The display uses a local bitmap font with a six-pixel character advance, down from Topaz's eight. Capital glyphs are five pixels wide and six high. The seventh row allows descenders. The large pixel logo stays in place. The font comes from A.L.F.'s own glyph data and uses Kickstart graphics for text rendering.

The header and footer are drawn once. Selection changes within the viewport redraw the old row, the new row and the preview. Scrolling redraws the list when its contents shift, and a favourite change within the main list redraws the affected row. The preview and game rows are cached as native bitmaps so navigation can transfer them with the blitter. Topaz and direct row rendering serve as allocation fallbacks. If the full preview cache cannot be allocated, A.L.F. decodes into a single preview buffer as needed.

Eight scripted emulator states passed on Kickstart 1.3 and 2.04, including dialogue dismissal and favourite toggling. Frame comparisons verify that selection changes pixels only within the two expected rows and the preview, dismissing the dialogue restores the preceding frame exactly, and toggling a favourite changes only its row.

## Navigation speed and Kickstart 2.04

The active emulator targets are Commodore Kickstart 1.3 rev 34.5 and 2.04 rev 37.175 on the same cycle-exact PAL A500/68000 profile with 512 KiB chip and 512 KiB slow RAM. The 2.04 ROM's SHA-1 is `c5839f5cb98a7a8947065c3ed2f14f5f42e334a1`. FS-UAE reported CRC32 `C3BDB240`. Both local ROMs are ignored by Git. [FS-UAE ROM identification](https://fs-uae.net/docs/kickstart-roms/)

| Scripted operation | Previous drawing path, KS1.3 | Cached drawing, KS1.3 | Cached drawing, KS2.04 |
| --- | ---: | ---: | ---: |
| Move within the visible list | 343.9 ms | 18.4 ms | 16.0 ms |
| Shift the list viewport | 158.5 ms | 37.0 ms | 30.1 ms |
| Prepare and draw the first menu | 547.4 ms | 872.0 ms | 835.5 ms |

These are single scripted emulated PAL samples at the same profile settings, measured in guest scanlines through completion of the blitter. Startup here begins after opening the graphics window and excludes floppy loading. The timing probe uses Paula's beam position and a VBlank count. The initial CIA-B timing experiment gave inconsistent samples and was discarded because Kickstart graphics uses that counter. [Commodore hardware reference](https://www.amigadev.elowar.com/read/ADCD_2.1/Hardware_Manual_guide/node012E.html)

The preview was the largest cost. Each selection used to run hundreds of graphics operations to paint the artwork. The build now rasterizes the original pictures into Amiga bitplanes. The launcher expands them into chip RAM and prepares the row and preview tiles once. That shifts work and memory to startup and keeps regular selection to a few bitmap copies. Keyboard and mouse messages now wake the application immediately through the Intuition port. A low-priority VBlank server keeps the joystick at video cadence. [Exec interrupt server convention](https://amigadev.elowar.com/read/ADCD_2.1/Includes_and_Autodocs_2._guide/node0326.html)

The smoke test checks scripted native UI operations and frame differences. Physical controller delivery, physical A500 performance and end-to-end input latency remain unmeasured. The current launcher still runs the sample library and simulated selection.

## Repeat the native smoke capture

```sh
python3 tools/build_ui.py --smoke
python3 tools/smoke_ui.py
python3 tools/build_ui.py       # leave normal build as the default output
```

The emulator-only smoke image calls UAE's diagnostic trap after completed frames, passing the live bitmap pointer. The runner enables UAE's diagnostic boot ROM, reads bitmap metadata and each plane through console-debugger memory dumps, decodes PNGs and exits. It uses no OS screen-capture/input privileges. Do not boot `ALF-UI-smoke.adf` on real hardware. Probe calls are excluded from the normal image. The runner currently supports this local macOS FS-UAE location and version; paths with spaces are not supported by the debugger's dump command. Runtime captures and console transcript are under ignored `build/screenshots/`.

Direct macOS capture/input probes reported unavailable permissions. No permission settings changed. An initial interactive capture was interrupted by an emulator close; the complete scripted capture then passed for all five states with exit status zero.

## Checks and remaining limits

18 host unit tests pass, including fixed DA wire vectors, catalog/slot inspection, UI state invariants over 20,000 actions, and boot checksum/HUNK parser rejection cases. The native UI and bootblock compile with warnings treated as errors. The packer accepts only the loader's bounded executable subset (up to 32 hunks and 16-bit copy/relocation counts), validates relocation ranges and emits the Amiga boot checksum.

The renderer transfers cached bitmap regions for the list and preview. Frame time and responsiveness on physical hardware remain unmeasured. Bootloader disk-read retry is unbounded, and failure recovery is prototype quality. Physical keyboard, mouse and controller delivery, minimum RAM beyond the tested profile, NTSC and real hardware graphics still need validation. Native screen inspection establishes rendering and state transitions only; Gotek transport, session changes, saves and automatic reset return remain separate work.

## Sources and decisions

[Public-domain reference bootloader](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/adf/bootblock.S), reused with its notice and local COPYING. [FS-UAE v3.2.35 source](https://github.com/FrodeSolheim/fs-uae/tree/4ae7ddaec50b567ed80d71ffbff067cb58e945a3) was inspected for `uaelib.cpp`, `expansion.cpp`, `cfgfile.cpp` and `debug.cpp`; no upstream modifications. Its startup debugger setting is gated by a stubbed `debuggable()`, so the test uses explicit guest diagnostic calls. Its debugger screenshot command is also stubbed, motivating read-only framebuffer capture. [FS-UAE ROM documentation](https://fs-uae.net/docs/kickstart-roms/) documents the explicit internal replacement option. ADR 0005 records the build/rendering choice.
