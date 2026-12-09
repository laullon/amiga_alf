# A.L.F. — Amiga Launcher for FlashFloppy

A native, bootable Amiga game browser backed by a Gotek USB library. Project started 2026-12-08. **Native UI prototype available:** boots from its own ADF without Workbench. A sample library supports navigation and simulated selection. The read-only Gotek diagnostic passed on an STM32F105 Gotek running FlashFloppy 3.28 and 3.44. The standalone test selected and booted a second ADF on the real Amiga. A graphical build tests that same launch path with a known bootable disk.

The intended experience is power on → menu → select game → reboot into game → use Gotek controls for multidisk swapping → return to menu after restart. The [boot and return guide](docs/boot-and-return.md) covers stock power-on setup and the warm-return shortcut prototype. Automatic keyboard-only return remains under investigation.

The provisional launcher target is an Amiga 500 with Kickstart 1.3, 1 MB RAM, OCS/68000, no HDD and a software-only setup with an ADF library. The Gotek tests used a user-identified STM32F105 with FlashFloppy 3.28 and 3.44.

## Run the proof of concept

Python 3.10+; no packages required. Run from this directory:

```sh
python3 tools/alf.py scan /path/to/USB > /tmp/alf-catalog.json
python3 tools/alf.py command select-slot 3
python3 tools/alf.py inspect-hxc /path/to/USB/HXCSDFE.CFG
python3 -m unittest discover -s tests -v
```

Scan emits a deterministic JSON inventory to stdout and never writes to the collection. Each image remains a separate entry until multidisk identity is explicitly established. The command tool prints a 512-byte Direct Access command sector as hexadecimal; it sends nothing to hardware. JSON is a desktop interchange experiment, not the Amiga wire format. `inspect-hxc` reads existing v2 slot-mode configurations without writing, reports assigned slots and cluster references, and rejects malformed/unsupported layouts. It does not verify references against the FAT volume.

The native payload codec and Direct Access sector parser are host-tested. The C check requires a host `cc` compiler (otherwise explicitly skipped).

## Project map

- `tools/`: runnable desktop experiments; language choice remains open.
- `amiga/`: native launcher integration and build gate.
- `firmware/`: FlashFloppy integration boundary; no fork changes yet.
- `research/upstream/`: ignored read-only reference clones.
- [Requirements](docs/requirements.md), [architecture](docs/architecture.md), [research](docs/research-log.md), [roadmap](docs/roadmap.md), [progress](docs/progress-log.md), [decisions](docs/adr/README.md), [launch sequence](docs/launch-sequence.md) and [reset experiment](docs/reset-experiment.md).

No ROMs, games, third-party game artwork or firmware binaries are redistributed. The small public-domain boot loader is reused with attribution; source details are recorded in the license notes. Licensing for A.L.F. is pending; upstream licenses remain applicable. See [license notes](docs/licensing.md).

## UI development in an emulator

The UI boots in local FS-UAE without Workbench and uses a simulated library. From the project directory:

```sh
sh tools/bootstrap_toolchain.sh      # pinned compiler, macOS arm64; local install only
python3 tools/build_ui.py
python3 tools/run_ui.py  # defaults to .local/roms/kick34005.A500
# For Kickstart 2.04: python3 tools/run_ui.py --kickstart .local/roms/kick37175.A500
```

Arrows up/down select a game; left/right switch categories. Enter/Space opens the simulated launch screen; Enter/Escape returns. F toggles an in-memory favourite. Mouse clicks select rows, tabs and PLAY. The native code also handles port-2 joystick directions/fire; physical controller input is not yet verified. The runner disables keyboard joystick emulation so arrows reach the UI; configure a controller separately when testing one.

![A.L.F. library in FS-UAE with Kickstart 1.3](docs/screenshots/alf-library.png)

See [UI build and test results](docs/ui-prototype.md), [emulator testing](docs/emulator-testing.md) and `emulator/alf-ui.fs-uae`. Images and downloaded tools stay in ignored `build/` and `.local/`.

## Test a real Gotek

Build with `python3 tools/build_ui.py --gotek-test`. Select `build/ALF-GOTEK-TEST.adf` on a Gotek installed as DF0, boot the Amiga and press Enter. The test reads the firmware string and slot from the FlashFloppy status sector, then checks that the boot disk is readable again. See the [hardware test instructions](docs/gotek-test.md). Use `--gotek-launcher` for the one-entry graphical launch test with the bootable fixture.

## External USB game catalog

Build the launcher with `python3 tools/build_ui.py --usb-catalog` and place `ALFRUN.ADF` alongside the game folders. Put `ALFCAT.TXT` at the USB root. The menu reads that file at startup. Replacing the catalog updates the menu using the same launcher ADF. The generator and physical test instructions are in the [runtime catalog guide](docs/gotek-test.md#load-the-game-catalog-from-usb).
