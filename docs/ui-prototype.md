# Native launcher UI

> Development history. For the current setup, controls and return procedure, use the [first-tester guide](first-test-guide.md).

The original layout below is now shared by the official runtime and emulator. The measurements in this page describe earlier UI development; current emulator commands are in [emulator testing](emulator-testing.md).

The A.L.F. launcher boots from a raw 880 KiB ADF and opens its own 320×256 eight-colour screen on a 68000. It runs without Workbench or an HDD. The boot block loads and relocates its HUNK executable. The sample library has eight games, six visible rows, genre, year and disk count columns, category tabs, favourites and a simulated launch dialog. Metadata is illustrative, and favourites live in memory.

Use Up and Down to select a game, Left and Right to switch categories and F to toggle a favourite. Enter, Space or the Play button opens the simulated launch dialog. Enter or Escape dismisses it. The mouse selects tabs and rows. Port 2 joystick directions and fire are implemented. Physical input still needs testing.

![Full-width A.L.F. library on Kickstart 1.3](screenshots/alf-library.png)

[Scrolled library](screenshots/alf-library-scroll.png) · [Simulated launch dialog](screenshots/alf-library-launch.png)

## Build and run

```sh
sh tools/bootstrap_toolchain.sh
python3 tools/build_ui.py --emulator
python3 tools/run_ui.py
```

The pinned [AmigaPorts v16.2-rc27 toolchain](https://github.com/AmigaPorts/m68k-amigaos-gcc/releases/tag/v16.2-rc27) bootstrap targets macOS arm64. Set `ALF_TOOLCHAIN` for another compatible installation. The regular image is `build/ALF-emulator.adf` and the manifest is `build/ALF-emulator-build.json`. The runner defaults to the local `.local/roms/kick34005.A500`. Pass `--kickstart` for a different ROM. Both ROMs are ignored by Git.

The 2026-12-09 build uses 30,720 bytes for screen bitplanes, 36,480 bytes for 16 cached row tiles and 504 bytes for the font bitmap. Its regular executable uses 6,824 bytes for loaded hunks. These figures exclude OS, window and stack allocations. Topaz and direct row drawing handle allocation fallback.

## Repaint and emulator results

Changing the selection within the visible list repaints only the two affected rows. A favourite toggle in the All view repaints its row, scrolling redraws the list region and closing the modal restores the underlying screen. The compact font uses a six-pixel character advance, and the renderer blits prepainted rows when memory allows. The keyboard and mouse wake the application through the Intuition port. Port 2 joystick polling uses a VBlank interrupt.

Both Kickstart 1.3 rev 34.5 and 2.04 rev 37.175 passed all eight scripted states in FS-UAE 3.2.35. The profile uses a cycle-exact PAL A500 with 512 KiB chip and 512 KiB slow RAM. Frame comparisons verify that selection changes stay inside the two rows, dialog dismissal restores the previous frame exactly and favourites only change their own row.

| Operation | Cached preview, KS 1.3 | Full-width list, KS 1.3 | Cached preview, KS 2.04 | Full-width list, KS 2.04 |
| --- | ---: | ---: | ---: | ---: |
| Move within visible rows | 18.4 ms | 9.9 ms | 16.0 ms | 8.0 ms |
| Scroll the list | 37.0 ms | 25.5 ms | 30.1 ms | 22.3 ms |
| Prepare and draw first menu | 872.0 ms | 410.2 ms | 835.5 ms | 355.8 ms |

Measurements are single scripted PAL samples from guest scanlines through completion of blitter work. First-menu timing starts after the graphics window opens. Physical frame times and input latency remain unmeasured.

```sh
python3 tools/build_ui.py --emulator --smoke
python3 tools/smoke_ui.py
python3 tools/smoke_ui.py --kickstart .local/roms/kick37175.A500
```

The smoke image uses a UAE diagnostic trap to read live screen planes after scripted input. Use `ALF-emulator-smoke.adf` only with FS-UAE. Use the official `build/ALF.adf` and [first-tester guide](first-test-guide.md) for hardware; the standalone drive diagnostic has been removed. Effective boot behavior, controller input, NTSC and physical graphics performance remain to be checked.

The public-domain boot loader keeps its source notice and local COPYING. The FS-UAE debugger path and the ROM selection are covered in the earlier research log. [Reference boot loader at f7d5406](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/adf/bootblock.S) · [FS-UAE v3.2.35 source](https://github.com/FrodeSolheim/fs-uae/tree/4ae7ddaec50b567ed80d71ffbff067cb58e945a3) · [FS-UAE ROM identification](https://fs-uae.net/docs/kickstart-roms/)
