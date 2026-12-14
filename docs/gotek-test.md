# Read-only Gotek hardware test

> Development history. For the current setup, controls and return procedure, use the [first-tester guide](first-test-guide.md).

**Historical experiment log.** The standalone diagnostic, swap, boot-target and timing modes described below have been removed. Use the [first-tester guide](first-test-guide.md) for the official launcher and [emulator testing](emulator-testing.md) for current test commands.

## Preparing the user's test stick

For each A.L.F. hardware test, copy the required ADFs to the mounted `AMIGA_GOTEK` stick, verify each against its build, and safely eject the stick. Then provide the exact boot filename, input to start the test, and expected on-screen result.

## Run on the Amiga

1. Copy `build/ALF-GOTEK-TEST.adf` to the Gotek USB stick. Choose it on the Gotek and boot the Amiga with the Gotek configured as DF0.
2. Press Enter at the A.L.F. test screen. Keep the image selected while the test runs. Expect about 12 seconds on a PAL Amiga.
3. Record the result exactly as shown. A Direct Access pass reports the firmware string, current slot and data sector count. The second result, `PASS: Boot disk readable again`, confirms the test could reread the same boot block after the probe. It runs even if the Direct Access read times out. If the test fails, also record the Gotek display and whether it briefly showed `Direct Access` or `D-A`. Reset the Amiga to repeat the test.

The test is for a Gotek booting as DF0. A mechanical floppy drive cannot provide this virtual track. The boot ADF and any game files on the stick remain read-only during the test. The diagnostic sends no firmware update, USB write, slot change or game-launch command. This test checks the status reply and the return to the current disk. Selecting a different image, swapping disks and reset behavior still require separate physical tests.

## Physical result

On 2026-12-09 the user reported a successful run on their Amiga with a Gotek using an STM32F105. The diagnostic displayed FlashFloppy **3.28**, current slot **7** and **8 data sectors**. The sector count is the size of the Direct Access data window, independent of the number of game disks. The user subsequently reported completing a firmware update. The revised ADF returned `PASS: Boot disk readable again` on the real hardware. The user also confirmed `PASS: Direct Access replied` and FlashFloppy **3.44** on that run. Both the upgraded firmware status and the fresh read of the original ADF passed.

## Build and verification

```sh
python3 tools/build_ui.py --gotek-test
python3 -m unittest discover -s tests -v
python3 tools/build_ui.py --gotek-test --smoke
python3 tools/smoke_ui.py --gotek-test
```

The bootable hardware disk is `build/ALF-GOTEK-TEST.adf`. The `-smoke.adf` build starts the test automatically and calls the UAE debugger, so use that build only in FS-UAE. Kickstart 1.3 and 2.04 both reached the expected read timeout with an ordinary emulated ADF and recovered to the results screen after returning to track zero. Both Kickstarts also reread matching boot-block bytes from the emulated disk after the timeout. A synthetic valid sector and corrupted variants exercise the parser on the host.

The diagnostic displays the version string returned by the drive, which FlashFloppy's `da-report-version` setting can override. The USB configuration inspected before the test had `max-cyl = 255` and an empty version override.

## Implementation and evidence

The boot loader passes the original trackdisk request. The test verifies its unit is DF0 and stops its motor through trackdisk before taking the controller through `disk.resource`. The builder limits the payload to cylinder zero. The test also checks the track-zero signal before issuing any seek. It steps to cylinder 255, side 0, and captures up to two word-aligned, 8,192-word Paula DMA buffers. It accepts IBM MFM sector 0's 512-byte data only after validating the cylinder, side, sector and length, both CRCs and the `HxCFEDA` signature. Cleanup stops DMA, steps outward until the track-zero signal reappears within 255 steps, turns the motor off and releases the resource. The code only arms DMA with the write bit clear. It uses frame waits for the step interval and DMA timeout. For the remount check, the diagnostic uses trackdisk `CMD_CLEAR` before each `CMD_READ` of the 1 KiB boot block. It compares all bytes before and after the raw access and reports a read error or a mismatch separately from the Direct Access result. These timings and real drive electrical behavior still need physical validation.

- Checked the Amiga CIA floppy signals and the Paula DMA setup against the Commodore hardware reference. [Amiga Hardware Reference Manual, chapter 8](https://www.theflatnet.de/pub/cbm/amiga/AmigaDevDocs/hard_8.html)
- Checked that the trackdisk clear command invalidates the track buffer and forces the next read to reach the drive. [CMD_CLEAR Autodoc](https://d0.se/autodocs/trackdisk.device/CMD_CLEAR)
- Checked controller ownership and cleanup against the Commodore resource interface. [disk.resource Autodocs](https://bastya.net/AmigaDevDocs/disk.html)
- Checked native seek direction, side selection and MFM sync against the pinned reference selector. [Selector source at f7d5406](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/amiga.c)
- Checked the status sector and v3.44's framing and version override against FlashFloppy's source. The physical pass was on v3.28. [Pinned FlashFloppy source at 469781f](https://github.com/keirf/FlashFloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/image/da.c) · [FlashFloppy v3.44 DA source](https://github.com/keirf/flashfloppy/blob/v3.44/src/image/da.c)

## Switch to a second ADF

Build with `python3 tools/build_ui.py --gotek-swap`. With the Gotek in native navigation mode, place `build/ALF-GOTEK-SWAP.adf` and `build/ALFTGT.ADF` in the USB root with those names. Select the swap-test ADF as DF0, boot the Amiga and press Enter. Leave the Gotek on that selection until the test finishes. Report the command result and whether the screen says `PASS: ALFTGT.ADF mounted`. Reselect the launcher or diagnostic on the Gotek before resetting, because `ALFTGT.ADF` is a synthetic data disk.

On a valid CRC-checked status reply, the swap build sends one FlashFloppy `SELECT_NAME` command to virtual sector zero. It checks for a reply with the command counter advanced by one and reports the acknowledgement separately from the result of reading the disk. After seeking back to track zero, it attempts up to three uncached reads and checks all 512 bytes of the synthetic target sector. This verifies which image is actually readable. The command can cause FlashFloppy to save the newly selected image in its normal startup configuration. The swap test sends no USB-sector write command and the separate regular UI and read-only diagnostic do not switch images. An uppercase 8.3 target name avoids relying on long-name handling or case conversion, which matters because 3.44's lookup compares the name bytes. [3.44 command and named-sector framing](https://github.com/keirf/flashfloppy/blob/v3.44/src/image/da.c) · [3.44 name lookup and selection persistence](https://github.com/keirf/flashfloppy/blob/v3.44/src/main.c)

The host test checks the command payload, MFM words and CRC against a fixed vector. In FS-UAE on Kickstart 1.3 and 2.04, the swap build received no status from a plain ADF, skipped the command and reread the original boot block. On 2026-12-09 the user reported `PASS: ALFTGT.ADF mounted` on the real Gotek. This confirms it selected the second image and the Amiga read its matching sector. The acknowledgement line was not reported.

## Reboot into the selected ADF

Build with `python3 tools/build_ui.py --gotek-boot`. Put `ALF-GOTEK-BOOT.adf` and `ALFBOOT.ADF` together in the USB root. Select the boot-test ADF as DF0, boot the Amiga and press Enter. After mounting and reading the marker from `ALFBOOT.ADF`, the Amiga will reset on its own. A successful boot displays `PASS: Booted ALFBOOT.ADF`. Reselect the launcher on the Gotek to return to A.L.F.

Both disks contain the same boot program. The target's exact 512-byte marker is in the last sector of cylinder zero, outside the boot block and executable. After reset, the boot program reads that marker and displays the pass screen. The reset path is gated on an attempted switch and a matching target sector. It uses Exec's ColdReboot on V36 and later and the documented Supervisor/ROM reset sequence on Kickstart 1.3. [Amiga Hardware Reference Manual, reset sequence](https://www.ikod.se/wp-content/uploads/2020/08/Amiga_Hardware_Reference_Manual_3rd_Edition.pdf#page=238) · [Exec ColdReboot Autodoc](https://amigadev.elowar.com/read/ADCD_2.1/Includes_and_Autodocs_2._guide/node059D.html)

In FS-UAE, the target reached its boot screen, called the real reset routine and reached the boot screen again on Kickstart 1.3 and 2.04. A separate boot-test smoke run on Kickstart 1.3 with a plain ADF skipped the switch and reset when it got no Direct Access reply. On 2026-12-09 the user reported `PASS: Booted ALFBOOT.ADF` after the switch-and-reboot test on the real Amiga. This establishes that the selected target booted after the launcher-controlled reset.

## Launch from the graphical menu

Build with `python3 tools/build_ui.py --gotek-launcher`. Keep the bootable fixture `ALFBOOT.ADF` from the switch-and-reboot test at the USB root and add `ALF-GOTEK-LAUNCHER.adf`. Boot `ALF-GOTEK-LAUNCHER.adf` as DF0. On the compact graphical menu, select **Boot test ADF** and press Enter, press joystick fire or click Play. A successful launch reboots into `PASS: Booted ALFBOOT.ADF`.

The graphical build targets that one known bootable fixture, with the same Direct Access, mount check and reset delay as the standalone diagnostic. It displays the launch attempt and keeps the menu available on failure. The separate `ALF-UI.adf` still uses the simulated catalog for layout and navigation tests. A USB-backed game catalog is the next prerequisite for launching games through this menu.

With a plain emulated ADF, the menu on both Kickstart 1.3 and 2.04 received no DA reply, skipped reset and restored the original menu pixels when the error was dismissed. The user reported `PASS: Booted ALFBOOT.ADF` after launching from the graphical menu on the real Amiga.

## Launch real games from a test folder

The test stick contains `ALFTEST/ALFGAMES.ADF` with a small catalog of the user's existing single-disk copies. Navigate into `ALFTEST` on the Gotek, select `ALFGAMES.ADF`, then boot or reset the Amiga. Use Up/Down in A.L.F. and press Enter on a game. The expected result is an automatic restart followed by that game's startup screen. To try the next title, reselect `ALFGAMES.ADF` on the Gotek before resetting the Amiga.

The launcher and all game ADFs must share the selected folder because FlashFloppy's native name lookup uses that directory. The host builder can embed a local test catalog with `python3 tools/build_ui.py --game-catalog path/to/catalog.json`. The catalog has a `games` list of objects with `title` and an uppercase 8.3 `image`, plus an optional `directory` relative to the manifest. Each image must be a standard bootable 880 KiB ADF. The build verifies the ROM boot-block checksum and computes a CRC-32 of the first cylinder plus one disk-specific sector. It rejects duplicate or indistinguishable boot disks. After selection, A.L.F. reads both locations from DF0 with the track cache cleared and resets only after both checks match. The known-marker fixture keeps its existing verification path.

The three curated images are International Karate +, Lotus Turbo Challenge 2, and R-Type. Their copies and generated catalog are kept local. FS-UAE on Kickstart 1.3 and 2.04 exercised moving the selection and starting a launch. With no Direct Access reply, the launch failed safely and dismissing the error restored the menu. The user reported that the real-game launcher worked on their Gotek.

## Two-disk Turrican II test

The user later reported that this Turrican II trial failed. The failure stage is unknown. The mixed Another World test below uses a different, matched release pair.

The dedicated `ALFMULTI` folder groups the launcher `ALFGAMES.ADF` with the two Turrican II images from the user's library. Start `ALFMULTI/ALFGAMES.ADF`, select **Turrican II**, and press Enter. A.L.F. verifies `TURR2_1.ADF` and restarts the Amiga into disk 1. When the game asks for disk 2, select `TURR2_2.ADF` on the Gotek while the game is still running. This stick is configured to insert the highlighted image after two seconds. Confirm that the game continues past its prompt. [FlashFloppy selector behavior](https://github.com/keirf/flashfloppy/wiki/Initial-Setup#eject-menu)

A local catalog entry accepts an ordered `disks` array instead of `image`. A.L.F. lists the set as one game, shows its disk count and uses only the first disk as the verified boot target. Additional disks stay alongside the launcher for manual changes through the Gotek. Secondary disks are checked for ADF size and can be data disks with no valid boot block. The ordinary single-image catalog format is still supported. Automatic disk changes and automatic return to the menu remain separate work.

## Mixed single-disk and multidisk test

Boot `ALFMIX/ALFGAMES.ADF` to try International Karate +, Another World, Lotus Turbo Challenge 2, and R-Type from the same menu. For Another World, A.L.F. selects `AWORLD1.ADF` and restarts the Amiga. When the game asks for disk 2, select `AWORLD2.ADF` on the Gotek while the game is running. A completed swap lets the game load past the prompt. To try a single-disk title after that, reselect `ALFMIX/ALFGAMES.ADF` before restarting.

The Another World copies in the user's `top` folder match the labeled disk 1 and disk 2 of the same release elsewhere on the stick. The three single-disk copies are the same inputs used for the previous real-game test. The mixed menu has one row for each title and shows the swap hint when Another World is selected. If Another World fails to start through the menu, booting `AWORLD1.ADF` directly provides a control for the game's own boot.

## Keep the Gotek selector inside the launched game

Boot `ALFPLAY/ALFGAMES.ADF` and launch Another World. On stock FlashFloppy 3.44, the test sends the name of the selected game's folder instead of an ADF filename. Native navigation enters the named directory and selects its first image. A.L.F. checks disk 1 with its uncached first-cylinder CRC-32 and a second CRC-32 from a disk-specific sector before restarting. The folder mount checks allow more time for FlashFloppy's auto-insert delay. [FlashFloppy 3.44 name lookup and folder navigation](https://github.com/keirf/flashfloppy/blob/v3.44/src/main.c) · [Native selector scope](https://github.com/keirf/flashfloppy/wiki/Image-Navigation-Modes)

Within `ALFPLAY/AWORLD`, the only disk images are `AWORLD1.ADF` and `AWORLD2.ADF`. The other titles each have a separate folder with one image. Stock FlashFloppy includes a parent directory entry. To return to the launcher, go up to `ALFPLAY`, select `ALFGAMES.ADF`, and restart the Amiga. Physical folder selection and the isolated disk cycle are the remaining checks.

For this layout, add a short uppercase `folder` to each catalog entry. Resolve its images relative to that subfolder and put the boot disk first in filename order. This test uses one folder per game and relies on the stick's existing native navigation, alphabetical folder sorting, and two-second file auto-insert. Flat single-image and multidisk catalogs still use the filename command.

## Load the game catalog from USB

Boot `ALFPLAY/ALFRUN.ADF` on the Gotek. The launcher shows **READING ALFCAT.TXT FROM USB** while it opens Direct Access. The expected menu has the four current titles. Launch Another World or a single-disk game to verify the entries still target their per-game folders.

The catalog is a separate `ALFCAT.TXT` at the USB root. New catalogs begin with `ALF2` and each subsequent line is `title|folder|boot-image|number-of-disks|cylinder-zero-crc32|sample-sector|sample-crc32`. Generate it from the JSON manifest with `python3 tools/write_catalog.py path/to/catalog.json ALFCAT.TXT`. Replace any `ALF1` catalog on the USB with the generated file; A.L.F. asks for a rebuild when a catalog has no sample-sector checks. The folder and image are relative to the launcher's folder in FlashFloppy. An empty folder selects the boot image directly. The runtime build accepts up to 64 entries in 5 KiB.

The loader reads sectors through a CRC-checked FlashFloppy Direct Access window. It sends `SET_LBA` only to the virtual command sector and reads the USB's FAT32 metadata and file data. The reader accepts a FAT32 volume at sector zero or in an MBR partition, with 512-byte sectors. It follows fragmented directory and file chains and reports when its bounded root scan is incomplete. It checks that the original launcher disk is readable again before showing game entries. Each A.L.F. ADF carries an identity marker in unused boot-sector padding, checked during the normal boot-block read and after a failed switch. If another disk remains mounted, Play stays blocked and the dialog tells the user to choose **Load Startup** or mount the A.L.F. disk. The bootblock retries payload reads three times, then releases the buffer and returns a boot error to Kickstart. [FlashFloppy 3.44 Direct Access implementation](https://github.com/keirf/flashfloppy/blob/v3.44/src/image/da.c) · [Microsoft FAT32 specification](https://cscie92.dce.harvard.edu/fall2025/Microsoft%20Extensible%20Firmware%20Initiative%20FAT32%20File%20System%20Specification%2C%20Version%201.03%2C%2020001206.pdf)

The host tests cover raw MFM data-sector decoding, a fragmented FAT32 catalog on a partitioned disk, missing and corrupt files, and text records. FS-UAE on Kickstart 1.3 and 2.04 exercised the menu with a test-only text fixture after the expected no-reply result. The ordinary ADF contains no fixture or built-in catalog. Connecting the physical Gotek is required to exercise the USB sector transport.

## 50-game performance test

Boot `ALFSPEED/ALFRUN.ADF`. This image reads `ALFSPEED.TXT` at the USB root so the regular `ALFCAT.TXT` and `ALFPLAY` test can coexist. It lists 50 titles with a separate folder per game. Another World is first and Spindizzy Worlds is last. The copies total 51 disks because Another World has two.

On the Amiga, time the interval from **READING ALFSPEED.TXT FROM USB** to the list. Tap Down within the first screen, then hold Down to scroll past the first six rows and check responsiveness until the last title. The emulator timings below isolate rendering after the catalog has been loaded. They use the actual 50-entry text as an emulator-only fixture.

| Operation | Kickstart 1.3 | Kickstart 2.04 |
| --- | ---: | ---: |
| Draw first menu | 189.6 ms | 179.8 ms |
| Change selection within the visible list | 28.6 ms | 25.4 ms |
| Scroll the viewport by one row | 69.9 ms | 64.1 ms |
| Reach the final row | 72.0 ms | 61.9 ms |

The renderer draws the visible rows directly when the catalog grows beyond eight entries. This bounds chip-memory use. The normal speed-test ADF reads its catalog from USB and the emulator measures render time independently of Direct Access.

Build a runtime launcher that reads a different root filename with `python3 tools/build_ui.py --usb-catalog --catalog-name ALFSPEED.TXT`. Generate or replace the text with `tools/write_catalog.py`. For emulator measurements, add `--smoke --catalog-fixture path/to/ALFSPEED.TXT` to the build and run `python3 tools/smoke_ui.py --catalog-speed`.

### Faster startup seeks

On the physical test the user saw the Gotek count to cylinder 255, read the catalog in Direct Access, then count back to zero. This is the expected transition into and out of the stock DD MFM Direct Access track. The original implementation waits a full video frame per STEP pulse. At 50 Hz, 255 steps take about 5.1 seconds in each direction. The test seeks back to track zero so the Amiga's trackdisk device resumes from the physical position it was using. [HxC Direct Access track reference](https://www.hxc2001.com/download/floppy_drive_emulator/SDCard_HxC_Floppy_Emulator_Direct_Access_mode.pdf)

`ALFFAST.ADF` is a comparison build for the same `ALFSPEED.TXT` catalog. It counts at least 64 completed scanlines between steps, roughly 4.1 ms. This keeps a margin over the reference selector's 3 ms cadence and targets roughly one second each way. The original fast build used this cadence for catalog reads. The current build also uses it for game selection and keeps the existing wait for the selected image to mount. [Amiga floppy timing reference](https://www.ikod.se/wp-content/uploads/2020/08/Amiga_Hardware_Reference_Manual_3rd_Edition.pdf#page=257) · [Reference selector seek code](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/amiga.c)

Build with `python3 tools/build_ui.py --usb-catalog --catalog-name ALFSPEED.TXT --fast-seek`. Place `ALFFAST.ADF` next to `ALFRUN.ADF` in the `ALFSPEED` folder. Compare the time from **READING ALFSPEED.TXT FROM USB** to **GAMES 50** and verify that the Gotek reaches cylinder 255, returns to zero, and shows the full list.

FS-UAE measured 10.04 seconds for the ordinary Kickstart 1.3 probe and 4.75 seconds for the faster one. Kickstart 2.04 completed the faster probe in 4.61 seconds. The emulator uses an ordinary ADF, so these timings include timeouts and exclude the real USB catalog read. The Kickstart 1.3 menu frames were identical between builds.

### Compare the on-screen phase timer

The timed comparison uses two boot images in `ALFSPEED`. Boot `ALFTIMED.ADF` for the one-frame step interval and `ALFFAST.ADF` for the roughly 4 ms interval. Both read the same root `ALFSPEED.TXT`. Record **TO 255**, **DA READ**, **TO 0**, and **TOTAL** from the top of each 50-game menu. Total includes motor and disk setup, waits between phases, and the final boot-disk reread. The timer counts Amiga VBlanks using Exec's reported frequency, so the display has frame-level resolution.

The three sampled emulator runs showed the four values and reached the last catalog entry. Kickstart 1.3 showed 5.10 seconds to seek inward with the baseline and 1.10 seconds with the faster build. The emulator tests use a plain floppy image, so they time the no-reply path. Real Gotek Catalog I/O and seek times come from the physical test.

The physical Gotek comparison produced the following readings for the same 50-game catalog.

| Build | To 255 | DA read | To 0 | Total |
| --- | ---: | ---: | ---: | ---: |
| ALFTIMED | 5.10 s | 6.26 s | 5.10 s | Unreported |
| ALFFAST | 1.12 s | 6.22 s | 1.12 s | 9.78 s |

The two seeks saved 7.96 seconds together. The Direct Access readings were within 0.04 seconds in this comparison.

### Verify faster game launch

The current fast build applies the scanline-paced STEP interval in both directions when selecting a game. It still waits for the selected folder to mount, rereads cylinder zero, compares its CRC with the catalog entry, and reboots once the boot disk is verified.

With `--catalog-speed`, the FS-UAE test now times an actual Play action after navigating the catalog. On a plain emulated ADF, it checks that the launcher requires a Direct Access response before attempting a switch, rereads the same boot block and restores the list when the error is dismissed. The game-launch probe took 10.61 seconds on the frame-paced Kickstart 1.3 build and 5.32 seconds on the fast build. The fast Kickstart 2.04 run took 5.05 seconds. These timings include the emulator timeout and omit a successful Gotek mount and reboot.

For the physical test, use the new build at the existing startup path `ALFSPEED/ALF.ADF`. Launch Hybris and observe the two seeks during **STARTING GAME**. The previously measured fast catalog seek was about 1.12 seconds each way on the same Gotek. Confirm the game still boots, then repeat with Another World and verify disk 2 is available through the normal selector.
