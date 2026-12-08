# Native launcher work area

`src/alf_da.c` and `include/alf_da.h` provide a C99 Direct Access payload encoder and status decoder. They use no Amiga OS headers or allocation and avoid unaligned multibyte loads. The host test uses deliberately unaligned buffers, fixed wire vectors and malformed inputs. `python3 -m unittest discover -s tests -v` compiles/runs it when `cc` is available; otherwise that test is explicitly skipped.

No m68k target binary or transport yet. See [launch sequence](../docs/launch-sequence.md) for the DA exit/remount boundary and remaining readiness gate. Status `selected_slot` means logical selection, not completed mount.

Reference: `research/upstream/selector/amiga/` at the revision in the research log. Its Makefile uses m68k-amigaos-gcc, m68k-amigaos-as, disk-analyse and a bundled Linux x86-64 exe2adf binary. This workspace is macOS; do not assume that binary runs here. A portable/pinned image-build pipeline must precede reuse. Reboot assembly has an older-Exec path, but Kickstart 1.3 compatibility is not yet demonstrated.

An installed Docker client was found, but its daemon is not running. No system packages were installed and Docker was not started. The upstream ffemu supports Linux/Windows and explicitly does not transfer floppy data; it may help configuration/UI tests but cannot establish DA wire interoperability.
