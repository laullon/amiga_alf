# A.L.F. starter preview — start here

**Experimental software: use at your own risk, without warranty.** Back up your USB, configuration and game saves. Use a spare FAT32 USB for the first test. The supplied optional firmware is ONLY for STM32F105 Goteks with an existing FlashFloppy bootloader; installing it on another MCU is unsupported and can require recovery.

This preview contains A.L.F., the single-disk homebrew game Solid Gold, a ready-made compressed ALZ2 catalog, and the optional Load Startup firmware. It targets a PAL A500/68000 with 1 MB RAM, at least 512 KiB Chip RAM, no HDD and a Gotek as DF0. The current menu has emulator coverage on Kickstart 1.3. The latest review fixes await a complete hardware retest.

## Copy and boot

1. Unzip the package on your computer.
2. Copy the **contents of `USBROOT`** to the root of a spare FAT32 USB. Do not copy the `USBROOT` folder itself. The root must contain `ALFCAT.BIN`, `FF.CFG`, `INIT_A.CFG` and the `ALF` folder. No catalog generation or compiler is needed for the included game.
3. For an existing stick, merge the supplied configuration keys into the active FF.CFG, preserving your interface/display/control settings. If you have an `FF/` directory, its configuration takes priority: put the merged FF.CFG and supplied INIT_A.CFG there. Do not overwrite your working configuration blindly.
4. Safely eject the USB, insert it into the Gotek, and turn on the Amiga. With stock FlashFloppy 3.44, the configured startup disk is `ALF/ALF.ADF`. If necessary, select it manually first.
5. Wait for A.L.F. to load the catalog. Use Up/Down to select a game and Enter to launch it. The Amiga should restart into the game. Left/Right changes categories, Space toggles a saved favourite and F1 opens favourites. Wait for FAVOURITES SAVED before turning off power. The games use a joystick in the normal game port; menu keyboard controls do not replace their own controls.

Solid Gold uses one disk. Use the full tutorial to add a matched multidisk game you own.

## Optional Load Startup firmware

The files in `FIRMWARE` are deliberately outside `USBROOT` so copying the starter library does not install firmware.

1. Confirm your MCU is **STM32F105**. Keep the correct stock FlashFloppy update and recovery instructions on your computer.
2. Move any existing `.upd` files out of the USB root. Copy `FIRMWARE/FF_Gotek-3.44-alf1.upd` to the root as its only update package.
3. Safely eject and insert the stick into the powered-off Gotek. Follow the [official FlashFloppy update procedure](https://github.com/keirf/flashfloppy/wiki/Firmware-Update): power on holding both direction buttons (or the supported Select/rotary alternative), release when the updater appears, and keep power stable until it finishes.
4. Confirm version `3.44-alf1`, then remove the update file from the USB root next time you connect it to your computer. This is an application update, not a bootloader update.

To return from a game, wait for disk writes to finish, choose **Load Startup** in the Gotek eject menu, wait for `ALF.ADF` to mount, then press **Ctrl–Amiga–Amiga**. With stock firmware, manually select `ALF/ALF.ADF` before the keyboard reset. Keyboard reset alone does not automatically remount A.L.F.

## Add your own games

The included `USBROOT/catalog.json` is editable. Extract `SOURCES/amiga_alf-source.tar.gz` on your computer. From the extracted `amiga_alf` directory, use Python 3.10+ to run the catalog generator with that JSON at its actual mounted USB path:

```sh
python3 tools/write_catalog.py /path/to/USB/catalog.json /path/to/USB/ALFCAT.BIN
```

Use a short uppercase folder per game. Inside it, readable names such as `D1 Full Game Name.adf` are supported. List disks in filename order with the boot disk first. Regenerate after replacing disks. See `SOURCES/amiga_alf-source.tar.gz`, containing the full first-tester tutorial in `docs/first-test-guide.md`.

## Problems and recovery

- Missing catalog: check the binary file `ALFCAT.BIN` is at the USB root, not inside `ALF` or `USBROOT`.
- No power-on menu: mount `ALF.ADF` manually, then check the active config location and startup path.
- Wrong disk / Restore A.L.F.: remount `ALF/ALF.ADF` using the Gotek. Dismissing an error alone does not restore its selected directory.
- Firmware update failure: stop and consult the official updater error guide for your board. Do not try another MCU's package.
- Rollback: restore your original configuration explicitly and mount your old disk. To remove the custom firmware, install the correct stock application update. Deleted config lines may leave persisted firmware settings in effect.

Record the Amiga model, Kickstart, RAM, Gotek MCU/firmware, error text and whether cold boot, each game launch and return worked. Do not attach ROMs or private game disks.

## Licenses and source

A.L.F. original code is GPLv3 only; exact project source and its license are included. The bootloader retains the Unlicense. The firmware menu patch is additionally available under the upstream Unlicense to permit distribution with FlashFloppy's component-specific terms. Full patched firmware source and FlashFloppy's notices, including STMicroelectronics and FatFs conditions, are included. The update executes only on the stated STM32F105 target.

The games retain their own public-domain release terms and credits; see `NOTICES/GAME-PROVENANCE.md`. Compiler runtime GPL and exception notices are included. `BUILD-INFO.json` identifies the build and `SHA256SUMS.txt` covers every other file in the ZIP. No Kickstart or Workbench ROM/software is supplied.

## Archive versions

Each starter ZIP includes the instructions and files for its own revision. Keep its ADF and catalog together. The current generator produces ALZ2. If you have an older text or ALZ1 catalog, regenerate it from your manifest before installing the current launcher.
