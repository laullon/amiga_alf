# A.L.F. first-tester tutorial

This guide sets up a game library on a USB, boots the native A.L.F. launcher, and explains the optional Load Startup firmware. Start with two games, including a multidisk title, before preparing a larger collection.

**Experimental software — use at your own risk.** Back up the entire USB and its configuration. Use copies of your game disks and keep a known working FlashFloppy firmware package. Interrupted writes can damage saves or images; an incorrect firmware update can require Gotek recovery. Read the [project risk notice and current limitations](../README.md) before proceeding.

## 1. What you need

- An Amiga with a Gotek configured as DF0. The current target is an A500/68000, PAL, 1 MB RAM, no HDD.
- FlashFloppy 3.44 and an OLED/LCD with working navigation controls. The hardware used during development has an STM32F105 MCU.
- A test USB with a FAT32 filesystem and 512-byte sectors. The reader supports a FAT32 volume directly or in an MBR partition. exFAT, NTFS and GPT-only layouts are outside this guide. Formatting erases data; prepare spare media and back up first.
- Standard 880 KiB ADFs, exactly 901,120 bytes each. Disk one must have a valid Amiga boot-block checksum. Other disks may be data disks. IPF, HFE and WHDLoad packages are not inputs to this catalog tool.
- Python 3.10+ and a checkout of this repository on your computer. The catalog generator needs no third-party Python packages.
- A matching current launcher ADF. Building it from source requires an Amiga compiler; the supplied installer supports Apple Silicon macOS. Automatic caching and catalog updates do not require a compiler or a collection-specific ADF.

Real Kickstart ROM files are needed only for local emulator testing. Nothing in this installation requires copying a ROM to the USB or publishing one.

## 2. Arrange copies of your game disks

Create this layout on the USB. The filenames below are examples; substitute the ADFs you own.

```text
USB root/
├── ALFCAT.BIN                 generated in step 3
├── ALF/
│   ├── ALF.ADF                launcher copied in step 4
│   ├── GAMEONE/
│   │   └── D1 My single disk game.adf
│   └── GAMETWO/
│       ├── D1 My two disk game.adf
│       └── D2 My two disk game.adf
└── FF/                        existing config directory, if you use one
    ├── FF.CFG
    └── INIT_A.CFG
```

Use uppercase game folder names with at most eight letters, digits or underscores and no extension. Inside them, use readable filenames such as `D1 Full Game Name.adf` and `D2 Full Game Name.adf`. For sets of ten or more disks use `D01`, `D02`, etc. to preserve order. Use printable ASCII without FAT-forbidden punctuation; filenames may contain up to 255 characters. Keep the launcher beside the game folders, not inside one of them: FlashFloppy resolves launch names in its current directory.

See the [readable filename guide](readable-disk-names.md) for importer behavior and migration of an existing library. Root launches without a game folder still need an actual uppercase 8.3 ADF name.

Each game folder must contain exactly its declared disk images. Leave extra selectable images and subfolders out. Disk one must sort first alphabetically; list all disks in filename order. Rename copies if necessary so the boot disk comes first. Dotfiles such as macOS `._D1 My two disk game.adf` are ignored by native FlashFloppy navigation.

Do not put the JSON manifest or a launcher ADF inside a game folder. Keep your working manifest on your computer. The starter pack also supplies an example at the USB root. Other unrelated collections can remain elsewhere on the USB.

## 3. Create and generate the game list

In the project directory on your computer, create a local `build` directory:

```sh
mkdir -p build
```

Save the following as `build/my-games.json`. Replace `/path/to/USB/ALF` with the actual location of the `ALF` directory you just prepared. On macOS that might be `/Volumes/AMIGA_GOTEK/ALF`; on Linux it might be `/media/yourname/AMIGA_GOTEK/ALF`. Use your mounted drive's path.

```json
{
  "directory": "/path/to/USB/ALF",
  "games": [
    {
      "title": "My single disk game",
      "folder": "GAMEONE",
      "image": "D1 My single disk game.adf"
    },
    {
      "title": "My two disk game",
      "folder": "GAMETWO",
      "disks": ["D1 My two disk game.adf", "D2 My two disk game.adf"]
    }
  ]
}
```

Supply genres to populate the scrolling category strip. Imported lists without genre facts default to UNKNOWN. The [offline genre guide](catalog-genres.md) describes bulk metadata joins and metadata-only updates.

To set a category, year and initial favourite, replace the first entry above with this one.

```json
{
  "title": "My single disk game",
  "folder": "GAMEONE",
  "image": "D1 My single disk game.adf",
  "genre": "ACTION",
  "year": 1991,
  "favourite": true
}
```

This object is one entry inside the `games` array, not a separate manifest. Genre is 1–9 uppercase letters/spaces; each distinct genre becomes an alphabetical category. ALL and FAVS stay visible while the genre strip scrolls. Year is four digits or omitted; favourite is a JSON boolean and defaults to false. This value is an initial default: Space or a click in the star column creates a saved ON/OFF user override. F1 opens FAVS. Same-path choices survive catalog changes, F9 and reset; wait for FAVOURITES SAVED before power-off. Left/right changes filters; the < / > buttons pan the category strip without changing the game list. The generator emits the single supported USB format: ALZ2 compressed blocks in `ALFCAT.BIN`.

Titles allow up to 23 printable ASCII characters. Do not use the `|` character. Use `image` for one disk or `disks` for an ordered set, never both. The launcher accepts up to 4,096 entries; the expanded catalog must fit 512 KiB. It reads compressed blocks into about 33 KiB of scratch memory and parses one block at a time. Keeping the manifest under ignored `build/` prevents private paths and library details from being committed accidentally.

Run from the project directory:

```sh
python3 tools/write_catalog.py build/my-games.json build/ALFCAT.BIN
```

The generator reads the real ADF files, validates the directory layout, and calculates disk fingerprints. Success produces binary `build/ALFCAT.BIN`, with bounded LZ4 blocks and per-block CRC checks. Copy that generated file to the **USB root**, outside `ALF/`.

Inside the compressed file, decoded ALF3 records have this shape; let the generator calculate the verification fields. Identical first disks shared by different releases are valid media equivalents. The tool still rejects identical copies masquerading as different disks within one set:

```text
title|folder|boot-image|disk-count|cylinder-crc32|sample-sector|sample-crc32|genre|year|initial-favourite
```

The JSON is your editable source list; the binary file is what the Amiga reads. Add games, change titles/order or replace disks by editing the JSON, rerunning the generator and replacing `ALFCAT.BIN`. Do not edit the binary file. Regenerate after replacing an ADF. Keep the matching ADF and catalog together; older text/ALZ1 catalogs require their older launcher. For the compressed-cache update, an existing ALZ2 `ALFCAT.BIN` can be kept. Preserve current favourites when replacing the ADF with the [preference-overlay workflow](compressed-adf-cache.md#build-and-update).

If validation fails, fix the reported image, name or folder before continuing. In particular, two disks with identical or insufficiently distinguishable content cannot form a safe boot selection with this preview's fingerprint scheme.

### Import a full existing collection

For collections whose filenames include title/year/publisher and explicit `(Disk 1 of 2)` tags, the importer can prepare the short-name layout for you. It does not scrape metadata or prove hardware compatibility. It chooses one complete set per filename title, prefers ordinary releases to tagged bad/hacked alternatives, and records every unselected alternative or unsupported image. Missing disks are not filled from a different language/release group. Review the report before copying; titles without a supported, complete bootable set stay out of the generated list.

On macOS/Linux, validate through a private local alias tree before copying game content. Substitute your actual library and mounted USB paths:

```sh
python3 tools/import_library.py /path/to/library /path/to/USB/ALF --report build/library-plan.json --stage build/library-check
python3 tools/write_catalog.py build/library-plan.staged.json build/ALFCAT.BIN
python3 tools/import_library.py /path/to/library /path/to/USB/ALF --report build/library-plan.json --apply-plan --copy
```

The first command writes a local plan and leaves the USB untouched; `--stage` creates host symlinks for validation. The second command calculates the usual two disk fingerprints. The final command copies the selected sets, verifies their SHA-256 and records a local copy journal. Existing source files are preserved. Copies are byte-checked through the filesystem; safely eject after installing the launcher/catalog so queued writes finish before removal. A partial copy can be resumed with the same plan; differing destination files stop the import instead of being overwritten. The importer checks allocation overhead and reserves 32 MiB before it starts. It removes only AppleDouble sidecars attached to its newly created destinations: macOS provenance metadata can otherwise consume one FAT cluster for every file and folder. Original source metadata is left alone. If there is not enough space, use a larger/spare USB.

Keep `build/library-plan.manifest.json` as the editable manifest pointing at the installed USB folders. For future updates, rerun `write_catalog.py` against that manifest after adding/removing games. Keep the report, manifest and journal locally; copy only `ALFCAT.BIN` to the USB root, then install the normal launcher as described below.

## 4. Prepare and copy the runtime ADF

Use the matching current `ALF.adf` if supplied with this revision. It works with any supported catalog and creates its cache automatically on the Amiga; normal users do not compile a private library into it. If building from source, follow these commands.

On Apple Silicon macOS, install the pinned project-local compiler once:

```sh
sh tools/bootstrap_toolchain.sh
```

On another host, provide a compatible Amiga toolchain and pass `--toolchain /path/to/toolchain` to the build command. Cross-platform compiler installation has not been automated or qualified here.

Build the launcher:

```sh
python3 tools/build_ui.py
```

This produces `build/ALF.adf`, which reads root `ALFCAT.BIN`. Copy it to the USB as **`ALF/ALF.ADF`**. Renaming the ADF file does not change the catalog name compiled into it. Keep the build's reported SHA-256 to compare the initial copy. ALF writes its cache into the ADF later, so a successful cache save changes that whole-file hash. Keep an untouched backup.

The current runtime compresses prepared cache records with LZ4 and refreshes unsupported old caches from ALFCAT.BIN. Normal first-boot caching needs no compiler; optional desktop prefill can preserve the latest favourites with `--preferences-from`. See the [compressed-cache guide](compressed-adf-cache.md).

There is one official runtime build, `ALF.adf`, using the previously hardware-tested seek interval. Use its default root catalog name `ALFCAT.BIN` for the layout in this guide.

For local graphics development use `python3 tools/build_ui.py --emulator`, producing `ALF-emulator.adf` with an illustrative catalog and simulated launches. Builds with `--smoke` or `--probe` are emulator-only tests. The old Gotek diagnostic, swap, boot-target, timing and embedded-game build options have been removed.

## 5. Configure power-on startup

Back up your existing `FF.CFG`, `INIT_A.CFG` and `IMAGE_A.CFG`, if present. If the USB already has an `FF/` directory, put the configuration files there. Otherwise use the USB root. Keep the active files together and avoid conflicting copies in both places.

Merge these settings into the active `FF.CFG`. Edit existing keys rather than appending duplicates, and preserve the interface, display and control settings for your machine:

```ini
nav-mode = native
image-on-startup = static
ejected-on-startup = no
folder-sort = small
sort-priority = folders
max-cyl = 255
autoselect-file-secs = 2
autoselect-folder-secs = 2
```

The launcher ADF must be writable for caching. If your active configuration forces `write-protect = yes`, change that key to `write-protect = no`; also clear the FAT read-only attribute on `ALF/ALF.ADF`. Preserve protection you want on individual game images. An unwritable launcher still loads the catalog but cannot save its prepared list.

Native directory entry and two-second auto-insert are part of this setup. Use `folder-sort = small`: the game folders are sorted, while a large library folder can fall back to unsorted enumeration. `always` may truncate a large directory when its sort arena fills. The catalog checks names but cannot inspect these firmware settings. Different sorting or disabled auto-insert can prevent disk one from mounting.

Create `INIT_A.CFG` in the same config directory with this single line and a final newline:

```text
ALF/ALF.ADF
```

The path starts at the USB root with no leading slash. The [startup example](../examples/flashfloppy/INIT_A.CFG) uses the same standard path.

Safely eject the USB from your computer. Insert it into the Gotek and power on the Amiga. The Gotek should select `ALF.ADF`. On first boot ALF reads and validates `ALFCAT.BIN`, saves its prepared library in the ADF, and displays your games. Wait for SAVING GAME LIST to finish. On later unchanged boots it checks the small source identifier and loads the saved records. This still involves Direct Access seeks to cylinder 255 and back; it avoids the full source transfer, decrunch and parse. A previous 3,145-game physical run measured 25.20 seconds for startup with a compressed cache. See the [hardware timing report](hardware-results/2026-12-13-compressed-adf-timing.md). Your library and hardware may differ.

Press **F10** after startup: CACHE SAVED means the refresh was stored, SAVED LIBRARY means reuse, and CACHE NOT SAVED means the list is usable but will be read again next boot. Press **F9** to force a full reread and rebuild, or hold the **left mouse button** while ALF starts. Regenerating a changed catalog automatically causes one refresh; replacing the launcher ADF starts with an empty cache. Saved favourites remain through F9 and catalog regeneration while game paths and the same launcher ADF are kept. Replacing the ADF with a fresh build resets its cache and preferences; back it up. FAVS NOT SAVED means the current choices are only in memory. See the [favourites and category guide](favourites-and-categories.md). See the [cache guide](identifier-based-adf-cache.md) for the accepted integrity policy and emulator measurements.

## 6. Optional: install the Load Startup firmware

You can test game launch with stock FlashFloppy 3.44 first. The custom firmware adds a convenient return action to the eject menu. It does not make Ctrl–Amiga–Amiga automatically remount A.L.F.

The experimental application is built from FlashFloppy v3.44 plus the project's patch, targets **STM32F105 / Shugart**, and identifies itself as **`3.44-alf1`**. Do not use this package on AT32 or other MCU models. A display showing a FlashFloppy version does not identify the MCU; confirm your board first.

No firmware binary is committed or published as a release download here. Follow the [firmware build instructions](../firmware/README.md) to create and verify `FF_Gotek-3.44-alf1.upd`, or use a package explicitly supplied for this project and your board with its matching checksum. A `.bin` is not the USB update package. This guide updates the application firmware, not the bootloader.

Before updating, save a stock STM32F105-compatible FlashFloppy update outside the USB root so you can restore it later. The official procedure and error descriptions are in the [FlashFloppy firmware update guide](https://github.com/keirf/flashfloppy/wiki/Firmware-Update).

1. Move old `.upd` files out of the USB root, then copy `FF_Gotek-3.44-alf1.upd` into the root as the only update package.
2. Safely eject the USB and insert it into the Gotek with the Amiga powered off.
3. Enter the FlashFloppy updater by powering on while holding both direction buttons; supported Select/rotary controls can be used as described in the official guide.
4. When the updater appears, release the buttons and let the update finish with stable power. Do not remove the USB or turn off power during programming.
5. Confirm the application reports `3.44-alf1` on the Gotek display.
6. After a successful update, move the update package out of the USB root when the stick is next connected to your computer.

An unchanged version means the update has not been confirmed. Stop and use the upstream error guide rather than trying packages for a different MCU. E01 can mean no compatible update was found; E02 indicates multiple update files. Repeated flash errors need upstream recovery instructions.

## 7. Launch, change disks and return

Use Up/Down to select a game and Shift+Up/Down to move a page. Type a letter to jump to the next matching title in the current category/FAVS; repeats cycle and wrap. Either Amiga key selects another random game in that list. Space toggles a saved favourite. Press Enter or joystick fire to launch. With the mouse, click a title once to select it or double-click to launch. The star column only changes favourites. Physical joystick coverage is limited.

A.L.F. sends the selection, leaves Direct Access, verifies the mounted game's fingerprints and reboots. Wait for the game to reach its own startup screen. A failed verification should leave an error dialog rather than rebooting into an unknown disk.

For a multidisk game, use the Gotek controls to select disk two when the game requests it. With the per-game folder layout, its disk images stay together. The native selector also provides a parent-directory entry. Let writes finish before swapping disks or returning to the launcher.

To return using stock firmware, navigate to `ALF/ALF.ADF` on the Gotek, wait for it to mount, then press **Ctrl–Amiga–Amiga**.

With the custom firmware, open the Gotek eject menu, choose **Load Startup**, wait for `ALF.ADF` to mount, then press **Ctrl–Amiga–Amiga**. The command restarts the Gotek; the keyboard shortcut restarts the Amiga. A complete power cycle also reloads the configured static startup image when the Gotek is powered by the Amiga.

## 8. Troubleshooting and rollback

| What you see | What to check |
| --- | --- |
| No A.L.F. on power-on | Select `ALF.ADF` manually first. Check DF0 setup, the active config directory and the exact `INIT_A.CFG` path. |
| Catalog missing | Put `ALFCAT.BIN` at the USB root and confirm the ADF was built for that filename. |
| Invalid catalog | Regenerate `ALFCAT.BIN` from JSON with the current tool and install its matching ADF. This build requires ALZ2. |
| Wrong/stale saved list | Press F9, or hold the left mouse button during startup, to reread the source and rebuild. Regenerate the source if its contents are wrong. |
| FAVS NOT SAVED | Check writable media and the current ALF image. Current stars remain usable in memory; restart after fixing the cause to retry. |
| CACHE NOT SAVED or full load every boot | Check that `ALF.ADF` is writable in FlashFloppy and on FAT. A failed save does not prevent use of the current list. |
| Root search limit reached | The bounded FAT32 root scan ended early. Try a spare test USB with fewer root entries; the file may exist beyond the scan limit. |
| FlashFloppy did not reply | Confirm compatible firmware and Gotek DF0 setup. An ordinary emulator ADF does not supply Direct Access. |
| Mounted disk does not match | Check disk order, folder contents, alphabetical sorting and auto-insert settings. Regenerate after changing ADFs. |
| Restore A.L.F. | Use Load Startup or manually mount `ALF/ALF.ADF`. Dismissing the dialog alone does not restore the drive's directory. |
| Load Startup missing | Confirm `3.44-alf1`, native mode, static startup and `ejected-on-startup = no`. |
| Firmware update fails | Check the MCU, compatible `.upd` file and upstream updater error guide. |

To undo the setup, restore your original configuration and startup files from backup. Explicitly restore changed FF.CFG settings: deleting the new lines alone may leave settings stored in firmware. Mount your previous working ADF manually. To remove the experimental menu command, install the correct stock application firmware using the same official updater procedure. If USB updating no longer works, follow upstream recovery instructions for your exact board.

## 9. First test report

Record your Amiga model, Kickstart version, memory, PAL/NTSC, Gotek MCU, firmware version, A.L.F. revision and catalog size. Then report these checks separately:

- Power-on reaches the menu after a game was previously selected.
- First refresh reports CACHE SAVED; the next boot reports SAVED LIBRARY with the correct count. Record F10 for each separately.
- Changing/regenerating one catalog entry causes one refresh, then reuse; F9 forces another rebuild.
- Space/row-star changes persist after SAVED and reset; F1 works, F9 retains overrides and overflowing categories remain reachable.
- A single-disk game launches and reaches its startup screen.
- A multidisk game launches, accepts disk two and continues.
- Stock manual return or Load Startup followed by Ctrl–Amiga–Amiga returns to A.L.F.
- A complete power cycle from disk two returns to the menu.
- A failed launch shows an error and does not reboot into the wrong disk.

Include the exact displayed error and what was mounted when a check fails. Do not attach ROMs, game images or private library paths. The current review changes need this hardware retest before being described as a qualified first release. A.L.F. is licensed under [GPLv3 only](../LICENSE); see the [licensing notes](licensing.md) for source and third-party notice requirements when distributing builds.
