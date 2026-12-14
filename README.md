# A.L.F. — Amiga Launcher for FlashFloppy

Browse a USB game collection on your Amiga, select a game, and reboot directly into it. A.L.F. boots from its own ADF without Workbench or a hard drive. It uses FlashFloppy Direct Access to read a catalog and select game disks on a Gotek.

**Preparing v1.0 for testing.** The current Afterglow build has passed Kickstart 1.3 emulator checks. Earlier builds launched real games on an A500 with a Gotek. The final build still needs a complete hardware run.

**[Download the starter preview ZIP](https://github.com/laullon/amiga_alf/releases/download/starter-preview-2/ALF-starter-preview-2.zip)** to try A.L.F. with Solid Gold. Open `START-HERE.md` in your starter ZIP. It matches that archive’s launcher and catalog and requires no compiler. **Bringing your own games?** Use the [library setup tutorial](docs/first-test-guide.md). Stock FlashFloppy 3.44 is enough to start.

## Use at your own risk

**A.L.F. and its experimental firmware changes are provided for testing, as is, without warranty. You use them at your own risk.** Bugs, interrupted disk writes, incorrect configuration or firmware installation can cause data loss, unusable disk images, or a Gotek that needs recovery. The authors and contributors accept no responsibility for damage or loss resulting from use. Back up your USB files and configuration, use copies of game disks, and keep a known working firmware package and recovery instructions before testing.

The custom firmware package described here targets **STM32F105 Goteks only**. Do not install it on a different MCU. Read the [firmware instructions and recovery procedure](docs/first-test-guide.md#6-optional-install-the-load-startup-firmware) before updating.

## Start here

Follow the **[first-tester tutorial](docs/first-test-guide.md)** for the complete setup:

1. Prepare a FAT32 test USB with one folder per game.
2. Import your collection or describe your games in a JSON manifest, then generate `ALFCAT.BIN`.
3. Use the matching runtime launcher ADF and copy it as `ALF/ALF.ADF` (source-build instructions are included).
4. Configure FlashFloppy to mount A.L.F. at power-on.
5. Launch a game and change multidisk images with the Gotek controls.
6. Optionally install the firmware that adds **Load Startup** to the eject menu.

Game disk filenames can be readable, such as `D1 Full Game Name.adf`; see the [filename and migration guide](docs/readable-disk-names.md).

The tutorial includes a complete USB layout, copyable examples, troubleshooting, rollback and a test-report checklist. The catalog generator runs on a desktop computer with Python 3.10+. Building an ADF from source requires the Amiga compiler; the bundled installer currently supports Apple Silicon macOS. A supplied matching ADF is universal: ALF creates and refreshes its cache on the Amiga, without a compiler or collection-specific build. The starter archive can be built with the [packaging instructions](docs/starter-pack-building.md).

## What works and what remains open

| Area | Current status |
| --- | --- |
| Native menu | Boots without Workbench; keyboard, mouse and joystick navigation with a nine-row game list and horizontal category tabs |
| Runtime catalog | Up to 4,096 entries; compressed ALZ2 blocks with a 512 KiB expanded limit |
| Favourites and categories | Saved star overrides, pinned ALL/FAVS and scrolling genre categories; emulator checked, physical tests pending |
| Saved library | Automatic cache in the writable launcher ADF; identifier-based reuse and F9 rebuild; physical retest pending |
| Launch | Selects a game folder, verifies its boot disk, then restarts the Amiga |
| Multiple disks | Use the Gotek controls within the selected game's folder |
| Power-on | FlashFloppy static startup can mount the launcher |
| Return from a game | Mount A.L.F. with the Gotek, then press Ctrl–Amiga–Amiga; optional Load Startup shortcut |
| Automatic return on keyboard reset alone | Not implemented |
| Artwork and scraping | Not included |
| Mouse and joystick | Input support exists; physical controller coverage remains limited |

The target is an A500/68000 with 1 MB RAM, PAL display, no HDD and a Gotek as DF0. Hardware work has used an STM32F105 with FlashFloppy 3.28 and 3.44. The tutorial targets 3.44. The current UI was tested under Kickstart 1.3. Earlier revisions also ran under 2.04; other Amigas, NTSC, different memory layouts and other Gotek MCUs need testing. Ordinary floppy emulation can exercise the UI but does not reproduce Gotek Direct Access.

![Afterglow library with twinkling stars and moving reflections in FS-UAE](docs/screenshots/afterglow-library.gif)

The [Afterglow preview](docs/emulator-testing.md#afterglow-preview) pairs a Copper sunset and game counter with a nine-row library. Use **← →** to choose a category and **↑ ↓** to pick a game. **ALL** and **FAVS** stay on the left as the genre tabs scroll. Each row shows the title, genre, year, disk count and favourite star.

Press Space or click the star column to toggle a favourite. F1 opens FAVS. Type a letter to cycle matching titles or press either Amiga key to pick a random game in the current list. **Enter**, joystick fire or a double-click on a game launches it. See the [keyboard controls](docs/keyboard-navigation.md). Changes save in the background to the writable launcher ADF, independently of the catalog cache. Wait for FAVOURITES SAVED before power-off. See the [controls and persistence guide](docs/favourites-and-categories.md). Optional catalog metadata supplies genre, year and initial favourites; omitted metadata is filled by the generator. No artwork is shown. The writable launcher ADF saves the prepared library automatically using [bounded LZ4 cache compression](docs/compressed-adf-cache.md). Unchanged boots compare a small catalog identifier and load the saved records without a whole-cache CRC. Press F9 to rebuild from the USB catalog, or hold the left mouse button at startup. Existing ALZ2 catalogs remain compatible with the compressed-cache update; see the [cache behavior and measurements](docs/identifier-based-adf-cache.md). Press F10 to view the loading timing report and transport counters; Escape returns to the library. See the [timing and assembler test notes](docs/mfm-timing-results.md).

See the [documentation index](docs/README.md) for user guides, design decisions and measured results.

## For developers

Maintainers preparing v1.0 should use the [release checklist](docs/release-checklist.md).

Read the [source walkthrough](amiga/README.md#following-the-code), [architecture](docs/architecture.md), [decisions](docs/adr/README.md) and [progress log](docs/progress-log.md). Older research and test notes preserve the experiments as they happened; use the [first-tester tutorial](docs/first-test-guide.md) for a new installation.

```sh
python3 -m unittest discover -s tests -v
```

The suite covers portable codecs, FAT/catalog handling, UI state and image packaging. Native C checks require a host C compiler. See [emulator testing](docs/emulator-testing.md) for graphics checks, [hardware experiments](docs/gotek-test.md) for recorded results, and [firmware building](firmware/README.md) for the patch workflow.

## Licensing and included content

A.L.F.'s original code and documentation are licensed under **GNU GPLv3 only** (`GPL-3.0-only`). You may use, modify and redistribute them, including commercially. When distributing covered binaries or modified versions, provide the corresponding source under GPLv3 and preserve the notices. See [LICENSE](LICENSE) and [licensing and provenance](docs/licensing.md). The Load Startup firmware patch also offers the Unlicense for compatibility with upstream firmware. Upstream components retain their separate terms, including the Unlicense bootloader and FlashFloppy's component-specific exceptions.

No Kickstart ROMs, game disk images, third-party game artwork, compiler archives or firmware binaries are committed here. Use game images you are entitled to use. Keep ROMs and private game collections local. A.L.F. is an independent project and is not an official FlashFloppy release.
