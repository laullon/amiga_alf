# Native launcher work area

`src/alf_da.c` and `include/alf_da.h` provide a C99 Direct Access payload encoder and status decoder. They use no Amiga OS headers or allocation and avoid unaligned multibyte loads. The host test uses deliberately unaligned buffers, fixed wire vectors and malformed inputs. `python3 -m unittest discover -s tests -v` compiles/runs it when `cc` is available; otherwise that test is explicitly skipped.

A native UI binary and bootable ADF can now be built with `python3 tools/build_ui.py`; see `ui/` and `boot/`. The separate `--gotek-test` build uses a read-only Paula/CIAB transport in `probe/` and portable IBM MFM/CRC validation in `src/alf_mfm.c`. See the [test instructions](../docs/gotek-test.md). See [launch sequence](../docs/launch-sequence.md) for the DA exit/remount boundary and remaining readiness gate. Status `selected_slot` means logical selection, not completed mount.

Reference: `research/upstream/selector/amiga/` at the revision in the research log. Its Makefile uses m68k-amigaos-gcc, m68k-amigaos-as, disk-analyse and a bundled Linux x86-64 exe2adf binary. This workspace is macOS; do not assume that binary runs here. The UI now uses a pinned native compiler and an independent Python ADF packer; it does not depend on the Linux packer. Reboot assembly includes an older-Exec path exercised with Kickstart 1.3 in FS-UAE. Hardware results and remaining checks are recorded in the [progress log](../docs/progress-log.md).

The native macOS arm64 compiler is installed in ignored `.local/toolchain/`. Docker is unnecessary for this UI build. An installed Docker client was found, but its daemon was not running when checked. No system packages were installed and Docker was not started. The upstream ffemu supports Linux/Windows and explicitly does not transfer floppy data; it may help configuration/UI tests but cannot establish DA wire interoperability.

## Following the code

Read the current runtime path in this order:

1. `boot/bootblock.S` reads the payload from sector one and relocates its HUNK segments. The image header supplies the read length. Read errors have a bounded retry count.
2. `ui/main.c` opens the native screen, loads the USB catalog, converts input into model actions, and draws changes. The launcher and simulated UI are selected by build defines.
3. `ui/model.h` and `ui/model.c` hold navigation state. List positions map through `ids` to game records; the renderer keeps a separate snapshot of the last displayed state.
4. `probe/direct_read.c` temporarily takes the floppy controller from `trackdisk.device`, steps to Direct Access cylinder 255, exchanges commands, returns to track zero, and verifies readable media. Transport results, command acknowledgements and disk verification are separate outcomes.
5. `src/alf_mfm.c` validates raw MFM framing and CRCs. `src/alf_da.c` encodes and decodes the sector payload without Amiga OS dependencies.
6. `src/alf_fat32.c` reads the bounded catalog file through a sector-reader callback. `src/alf_catalog.c` parses its ASCII records into caller-owned storage.
7. `probe/reboot.S` restarts the Amiga after the selected game passes the launch gate. It does not detect a player's later reset.

The host preparation path starts in `tools/write_catalog.py`, which calls the manifest validation and disk fingerprint helpers in `tools/build_ui.py`. That same build tool packages the bootblock and executable into an ADF. See the [catalog format and hardware procedure](../docs/gotek-test.md#load-the-game-catalog-from-usb).

## Memory and error handling

Paula DMA and blitter buffers use Chip RAM. UI state and parsed records have fixed capacities, and catalog parsing does not allocate memory. The portable codec, parser and FAT reader are compiled by the host tests; the direct controller transport requires an Amiga or suitable emulator.

A launch requires a successful probe, an acknowledged selection, and a matching disk fingerprint. After a failed switch, another relative selection is blocked until an A.L.F. disk is readable again. The restore dialog describes the manual Gotek action needed to recover.
