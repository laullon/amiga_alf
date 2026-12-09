# FlashFloppy integration

**Experimental firmware: use at your own risk.** Back up your USB and configuration and keep a stock recovery update. This build targets STM32F105 Goteks only. See the [complete first-tester tutorial](../docs/first-test-guide.md), including installation and rollback.

Power-on uses stock FlashFloppy's static startup image. The [boot and return guide](../docs/boot-and-return.md) describes the user flow and hardware checks.

## Load Startup experiment

[Patch](flashfloppy-v3.44-load-startup.patch) against [FlashFloppy v3.44, commit 830edcda740a1582d3dc76e0ee774b71ad400053](https://github.com/keirf/flashfloppy/tree/830edcda740a1582d3dc76e0ee774b71ad400053). The patch is confined to the eject menu. Choosing **Load Startup** uses the existing cancellation and eject path, waits for Select release, and restarts the Gotek through its normal startup path. The action is available for native static startup with automatic insertion enabled.

Use a separate upstream checkout. Install GNU Arm Embedded Toolchain 10.3.1 and ensure `arm-none-eabi-gcc` on PATH reports that version. A newer compiler previously stopped on warnings in upstream code. You also need Git, Make, Python 3 and the toolchain's binary utilities.

From the A.L.F. project directory, create a Python environment for the upstream update packer:

```sh
python3 -m venv .local/firmware-venv
.local/firmware-venv/bin/python -m pip install crcmod==1.7
```

In a separate directory, obtain and pin FlashFloppy:

```sh
git clone https://github.com/keirf/flashfloppy.git flashfloppy-alf-build
cd flashfloppy-alf-build
git checkout --detach 830edcda740a1582d3dc76e0ee774b71ad400053
arm-none-eabi-gcc --version
```

The remaining commands run inside that upstream checkout. Replace `/path/to/flashfloppy-v3.44-load-startup.patch` with the actual patch in A.L.F.'s `firmware/` directory. Apply it once to the clean pinned checkout, then build the application binary:

```sh
git apply /path/to/flashfloppy-v3.44-load-startup.patch
mkdir -p out/stm32f105/prod/shugart
make -C out/stm32f105/prod/shugart -f "$PWD/Rules.mk" ROOT="$PWD" \
  PYTHON=python3 FW_VER=3.44-alf1 mcu=stm32f105 target=shugart level=prod target.bin
```

Package the STM32F105 application with the tagged FlashFloppy updater tool. Use the Python environment created above; replace `/path/to/amiga_alf` with your A.L.F. checkout path:

```sh
/path/to/amiga_alf/.local/firmware-venv/bin/python scripts/mk_update.py old FF_Gotek-3.44-alf1.upd out/stm32f105/prod/shugart/target.bin
/path/to/amiga_alf/.local/firmware-venv/bin/python scripts/mk_update.py verify FF_Gotek-3.44-alf1.upd
```

The `FF_Gotek-*.upd` format supports the older STM32F105 bootloaders. The verified local package is `build/boot-return/firmware/FF_Gotek-3.44-alf1.upd`. Use the usual FlashFloppy USB update procedure with this as the only update file in the USB root. On the Gotek, confirm the firmware identifies itself as `3.44-alf1`, then follow the [warm-return test](../docs/boot-and-return.md#warm-return-shortcut-prototype). The author reported that the earlier installed prototype worked. The latest launcher review changes still need a full hardware retest; this is not broad firmware qualification. [FlashFloppy firmware update guide](https://github.com/keirf/flashfloppy/wiki/Firmware-Update)

## Patch license

The original A.L.F. Load Startup patch contributions are dual-licensed: GPLv3 or, at your option, the [Unlicense](COPYING). The permissive option permits integration with FlashFloppy's existing component-specific terms, including its STM32 USB code. Preserve upstream COPYING in any binary package. This does not relicense upstream code.
