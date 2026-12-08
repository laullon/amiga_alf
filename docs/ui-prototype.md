# First native UI prototype — 2026-12-08

## Delivered behavior

A native 68000 application boots from a raw 880 KiB ADF, opens its own 320×256 16-colour screen, and uses Kickstart/ROM system libraries without loading Workbench or mounting an HDD. The bootblock loads and relocates its HUNK executable. No DOS process or C runtime startup is used.

The prototype has an original pixel logo and procedural landscape preview, eight sample titles, six visible rows with scrolling, category tabs, in-memory favourites, empty-list handling and a visibly simulated selection dialog. Sample years, categories and disk counts are illustrative, not a verified game database. No game files or downloaded game artwork are present. State resets on reboot; there is no persistence or actual game boot.

Keyboard: up/down select; left/right filter; Enter/Space select; Enter/Escape dismiss; F favourite. Mouse: click row, category or PLAY. Joystick: port 2 directions/fire code is implemented; physical controller mapping and timing still require testing.

## Build and run

```sh
sh tools/bootstrap_toolchain.sh
python3 tools/build_ui.py
python3 tools/run_ui.py --aros
```

The bootstrap is for macOS arm64. Other hosts can set `ALF_TOOLCHAIN` to a compatible installation. The compiler remains local; no system package changes. Select `--kickstart /path/to/rom` instead of `--aros` to test an existing ROM. The normal image is `build/ALF-UI.adf`; it contains no emulator probe or Gotek command transport. The raw disk has no user-browsable AmigaDOS filesystem, by design; do not treat it as a Workbench data disk.

Pinned compiler: [AmigaPorts v16.2-rc27](https://github.com/AmigaPorts/m68k-amigaos-gcc/releases/tag/v16.2-rc27), `m68k-amigaos-gcc-16.2-rc27-arm64-darwin.tar.xz`. SHA-256 `52e26c1d5162cc98557c93888742e828656258633d58d165dae357a88e204577`, checked against the GitHub release asset digest before extraction. Compiler identifies as AmigaDev 16.2-rc27 / 16.2.1b. Flags include `-m68000 -mcrt=nix13 -nostdlib`; only arithmetic helpers from libgcc are linked. The source interface uses classic OpenScreen/OpenWindow/graphics operations; using 1.3 headers is not itself proof of KS1.3 execution.

`build/ui-build.json` records payload/image sizes, hunk allocation size and SHA-256 for each local normal build. The screen bitplanes consume 40,960 bytes, the preview buffer uses 9,280 bytes of chip RAM, and the font bitmap adds 504 bytes. The latest normal build allocates 8,624 bytes for the executable hunks. These numbers exclude all OS/window/font/stack allocations and are not a total RAM benchmark.

## Commodore Kickstart 1.3 emulator validation

The supplied `kick34005.A500` is the 256 KiB Commodore Kickstart 1.3 rev 34.5 ROM. Its SHA-1 is `891e9a547772fe0c6c19b610baf8bc4ea7fcb785`, matching the [preferred A500 ROM documented by FS-UAE](https://fs-uae.net/docs/kickstart-roms/). The emulator reported CRC32 `C4F0F55F` and mapped 512 KiB chip RAM plus 512 KiB slow RAM. The A500/68000 booted from the launcher disk without Workbench or an HDD.

The scripted native checks passed for the menu, keyboard selection, simulated launch, empty favourites and mouse selection. The smoke image uses UAE's diagnostic ROM for frame capture and exercises the input adapters directly. Physical input delivery and the Amiga/Gotek remain separate checks.

![A.L.F. running with Kickstart 1.3](screenshots/alf-menu-ks13.png)

```sh
python3 tools/run_ui.py --kickstart /absolute/path/to/kick34005.A500
python3 tools/build_ui.py --smoke
python3 tools/smoke_ui.py --kickstart /absolute/path/to/kick34005.A500
```

Kickstart smoke captures go to `build/screenshots-kickstart/`. The command reads the ROM directly from its supplied path. The ROM stays outside the repository and generated disk.

## Library design pass

The revised 320×256 screen uses mint highlights for the active category and game, a six-row list with a scroll indicator, a larger preview and a persistent control legend. The preview shows original space, racing, ruins or arena illustrations alongside the sample year and disk count. The current game stays visible as the list scrolls. Toggling a favourite in the main list preserves the scroll position. Mouse targets share the same bounds as the drawn tabs, rows and Play button.

![Library with a space illustration](screenshots/alf-library.png)

[Scrolled library](screenshots/alf-library-scroll.png) · [Simulated launch dialog](screenshots/alf-library-launch.png)

The six-state capture on FS-UAE 3.2.35 used the local Commodore Kickstart 1.3 ROM, the 1 MB A500 configuration and the bundled sample catalog. It verified the menu, next selection, simulated launch, empty favourites, mouse selection and scrolling back upward with the list already scrolled. The viewport model also passed the host tests. Frame timing and physical input remain open.

## Compact typography and incremental repaint

The display uses a local bitmap font with a six-pixel character advance, down from Topaz's eight. Capital glyphs are five pixels wide and six high. The seventh row allows descenders. The large pixel logo stays in place. The font comes from A.L.F.'s own glyph data and uses Kickstart graphics for text rendering.

The header and footer are drawn once. Selection changes within the viewport redraw the old row, the new row and the preview. Scrolling redraws the list when its contents shift, and a favourite change within the main list redraws the affected row. On Kickstart 1.3 the preview is assembled offscreen and transferred in one bitmap copy. The AROS test ROM uses direct card rendering with the same targeted screen updates. Topaz and direct card rendering serve as allocation fallbacks.

Eight scripted emulator states passed on Kickstart 1.3 and AROS, including dialogue dismissal and favourite toggling. Frame comparisons verify that selection changes pixels only within the two expected rows and the preview, dismissing the dialogue restores the preceding frame exactly, and toggling a favourite changes only its row.

## Earlier AROS validation

FS-UAE 3.2.35, A500/68000/OCS, PAL, configured 512 KB chip + 512 KB slow RAM, built-in AROS ROMs (20.05.2015; core CRCs 3AD2601F and A63586E4). The emulator also maps two extra 512 KB non-autoconfig regions for AROS: **this run does not qualify a real 1 MB / Kickstart 1.3 machine.**

The application booted without Workbench/HDD. A separate smoke image exercised the native raw-key adapter for down, Enter, Escape and F, and the mouse coordinate adapter for filter/row selection. Captured initial menu, next selection, simulated launch dialog, empty favourites and mouse-selected row. These scripted calls test native UI code on the emulated CPU; they do not prove physical host-key, mouse or joystick event delivery.

Screens below are decoded from the actual live screen bitplanes read through UAE's debugger with the application's palette. They are not desktop mockups and exclude the emulator window border and hardware mouse sprite.

![Initial menu](screenshots/alf-menu.png)
![Simulated selection](screenshots/alf-launch.png)
![Empty favourites](screenshots/alf-empty.png)

## Repeat the native smoke capture

```sh
python3 tools/build_ui.py --smoke
python3 tools/smoke_ui.py
python3 tools/build_ui.py       # leave normal build as the default output
```

The emulator-only smoke image calls UAE's diagnostic trap after completed frames, passing the live bitmap pointer. The runner enables UAE's diagnostic boot ROM, reads bitmap metadata and each plane through console-debugger memory dumps, decodes PNGs and exits. It uses no OS screen-capture/input privileges. Do not boot `ALF-UI-smoke.adf` on real hardware. Probe calls are excluded from the normal image. The runner currently supports this local macOS FS-UAE location and version; paths with spaces are not supported by the debugger's dump command. Runtime captures and console transcript are under ignored `build/screenshots/`.

Direct macOS capture/input probes reported unavailable permissions. No permission settings changed. An initial interactive capture was interrupted by an emulator close; the complete scripted capture then passed for all five states with exit status zero.

## Checks and remaining limits

17 host unit tests pass, including fixed DA wire vectors, catalog/slot inspection, UI state invariants over 20,000 actions, and boot checksum/HUNK parser rejection cases. The native UI and bootblock compile with warnings treated as errors. The packer accepts only the loader's bounded executable subset (up to 32 hunks and 16-bit copy/relocation counts), validates relocation ranges and emits the Amiga boot checksum.

The renderer updates changed screen regions directly and composes the preview in a small offscreen bitmap. Frame time and responsiveness on physical hardware remain unmeasured. Bootloader disk-read retry is unbounded, and failure recovery is prototype quality. Physical keyboard, mouse and controller delivery, minimum RAM beyond the tested profile, NTSC and real hardware graphics still need validation. Native screen inspection establishes rendering and state transitions only; Gotek transport, session changes, saves and automatic reset return remain separate work.

## Sources and decisions

[Public-domain reference bootloader](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/adf/bootblock.S), reused with its notice and local COPYING. [FS-UAE v3.2.35 source](https://github.com/FrodeSolheim/fs-uae/tree/4ae7ddaec50b567ed80d71ffbff067cb58e945a3) was inspected for `uaelib.cpp`, `expansion.cpp`, `cfgfile.cpp` and `debug.cpp`; no upstream modifications. Its startup debugger setting is gated by a stubbed `debuggable()`, so the test uses explicit guest diagnostic calls. Its debugger screenshot command is also stubbed, motivating read-only framebuffer capture. [FS-UAE ROM documentation](https://fs-uae.net/docs/kickstart-roms/) documents the explicit internal replacement option. ADR 0005 records the build/rendering choice.
