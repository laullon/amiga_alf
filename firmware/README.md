# FlashFloppy integration

Power-on uses stock FlashFloppy's static startup image. The [boot and return guide](../docs/boot-and-return.md) describes the user flow and hardware checks.

## Load Startup experiment

[Patch](flashfloppy-v3.44-load-startup.patch) against [FlashFloppy v3.44, commit 830edcda740a1582d3dc76e0ee774b71ad400053](https://github.com/keirf/flashfloppy/tree/830edcda740a1582d3dc76e0ee774b71ad400053). The patch is confined to the eject menu. Choosing **Load Startup** uses the existing cancellation and eject path, waits for Select release, and restarts the Gotek through its normal startup path. The action is available for native static startup with automatic insertion enabled.

From a local checkout of that revision, use GNU Arm Embedded Toolchain 10.3.1 to build the application binary:

```sh
git apply /path/to/flashfloppy-v3.44-load-startup.patch
mkdir -p out/stm32f105/prod/shugart
make -C out/stm32f105/prod/shugart -f "$PWD/Rules.mk" ROOT="$PWD" \
  PYTHON=python3 FW_VER=3.44-alf1 mcu=stm32f105 target=shugart level=prod target.bin
```

The raw binary is a compile check. Firmware installation and physical tests are pending.
