# Read-only Gotek hardware test

## Run on the Amiga

1. Copy `build/ALF-GOTEK-TEST.adf` to the Gotek USB stick. Choose it on the Gotek and boot the Amiga with the Gotek configured as DF0.
2. Press Enter at the A.L.F. test screen. Keep the image selected while the test runs. Expect about 12 seconds on a PAL Amiga.
3. Record the result exactly as shown. A Direct Access pass reports the firmware string, current slot and data sector count. The second result, `PASS: Boot disk readable again`, confirms the test could reread the same boot block after the probe. It runs even if the Direct Access read times out. If the test fails, also record the Gotek display and whether it briefly showed `Direct Access` or `D-A`. Reset the Amiga to repeat the test.

The test is for a Gotek booting as DF0. A mechanical floppy drive cannot provide this virtual track. The boot ADF and any game files on the stick remain read-only during the test. The diagnostic sends no firmware update, USB write, slot change or game-launch command. This test checks the status reply and the return to the current disk. Selecting a different image, swapping disks and reset behavior still require separate physical tests.

## Physical result

On 2026-12-09 the user reported a successful run on their Amiga with a Gotek using an STM32F105. The diagnostic displayed FlashFloppy **3.28**, current slot **7** and **8 data sectors**. The sector count is the size of the Direct Access data window, independent of the number of game disks. The user subsequently reported completing a firmware update. The revised ADF returned `PASS: Boot disk readable again` on the real hardware. The separate Direct Access result and firmware string from this run still need confirmation before the image-selection test.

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
