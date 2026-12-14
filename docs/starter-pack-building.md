# Building the starter ZIP

The ready-to-copy instructions are in [starter-pack.md](starter-pack.md). This page is for maintainers assembling the archive, not for users installing it.

## Inputs

Use Python 3.12+ for the packager's safe tar extraction API, a compatible Amiga compiler, Git, and a local FlashFloppy checkout containing tag v3.44 (`830edcda740a1582d3dc76e0ee774b71ad400053`). Build the launcher from the exact source checkout you intend to ship:

```sh
python3 tools/build_ui.py
mkdir -p build/starter-inputs
curl -fL https://aminet.net/game/jump/SolidGold.adf -o build/starter-inputs/SOLIDGLD.ADF
curl -fL https://aminet.net/game/jump/SolidGold.readme -o build/starter-inputs/SolidGold.readme
curl -fL https://aminet.net/game/jump/SolidGold_Source.lha -o build/starter-inputs/SolidGold_Source.lha
curl -fL https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-16.2.0/COPYING.RUNTIME -o build/starter-inputs/GCC-RUNTIME-EXCEPTION.txt
```

Game ADF hashes are pinned by the packager. A changed upstream `latest` download stops packaging until it has been reviewed again. Read the [game provenance](starter-games.md); preserve the author's readme and runtime exception verbatim.

Build and verify the STM32F105 application update following [firmware/README.md](../firmware/README.md). Place the verified `FF_Gotek-3.44-alf1.upd` at `build/boot-return/firmware/FF_Gotek-3.44-alf1.upd`. The packager pins the firmware hash from the tested local package; rebuilding with a different timestamp may change that hash. Review the binary and update the pin only after verifying its target, contents, source and update CRC.

## Package at release time

The default filename and the preview identifier in `BUILD-INFO.json` describe the preview. Before publishing v1.0, update both together and verify the source revision. Follow the [release checklist](release-checklist.md).

Commit the source changes first so the recorded revision matches the source archive. The packager exports tracked project files from the checkout, so keep that checkout clean. It exports pinned upstream firmware source and applies the recorded patch rather than exporting arbitrary local firmware changes.

```sh
python3 tools/package_starter.py --flashfloppy-source /path/to/flashfloppy
```

The output is `build/releases/ALF-starter-preview-2.zip`. The script validates game and firmware hashes, disk sizes and boot checksums, generates the catalog from the actual games, includes the sources and notices, and checks every member after reopening the ZIP. `SHA256SUMS.txt` covers every other member. It does not flash hardware or publish a release.

Hardware acceptance is separate: cold boot, each game launch, normal play, return to A.L.F. and a regression run with a multidisk game. The bundled game uses one disk. The pack remains an experimental preview until those checks are recorded for the current launcher.
