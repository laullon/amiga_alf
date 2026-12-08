# Phase-zero research log

Inspection date: 2026-12-08. Read-only shallow clones downloaded successfully after the restricted network could not resolve GitHub. No upstream mutations. Local clones are ignored, not embedded dependencies. Revisions identify what was inspected, not a claim that these are release versions.

## Source register

F = https://github.com/keirf/flashfloppy at `469781f68982f5d96c259f23b8869cd0776816cd`.
S = https://github.com/keirf/flashfloppy-hxc-file-selector at `f7d540627eba90dba1e02778dbfdc372c70fe614`.

- [F Direct Access implementation](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/image/da.c): `da_seek_track`, `da_read_track`, `process_wdata`.
- [F packed protocol structures](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/inc/da.h).
- [F main state/configuration](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/main.c): `cfg_init`, `set_slot_name`, dirty-slot processing.
- [F configuration example](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/examples/FF.CFG).
- [F Gotek floppy signal setup](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/gotek/floppy.c).
- [F Quick Disk signal setup](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/gotek/quickdisk.c).
- [S media bridge](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/media_access.c): `setlbabase`, `media_access_init`, `media_read`, `media_write`.
- [S command structure](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/hxcfeda.h).
- [S Amiga floppy code](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/amiga.c): cylinder-255 access.
- [S reboot](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/reboot.S).
- [S bootblock](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/adf/bootblock.S).
- [S build](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/amiga/Makefile), [S README](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/README.md).
- [Navigation documentation](https://github.com/keirf/flashfloppy/wiki/Image-Navigation-Modes), [initial setup](https://github.com/keirf/flashfloppy/wiki/Initial-Setup), consulted via web 2026-12-08; wiki pages are mutable, unlike pinned code above.

## Verified in inspected source (not hardware validated)

1. DA uses `HxCFEDA` plus NUL, 512-byte sectors, status/commands at sector zero. MFM DA cylinder is 255; default data-sector count is eight, plus status. `max-cyl=255` is documented as necessary for selector access. This is special MFM transport, not ordinary Amiga filesystem file I/O.
2. Commands implemented in `process_wdata`: NOP (0), SET_LBA (1), SET_CYL (2), SELECT_IMAGE (4), SELECT_NAME (10). SET_RPM (3) is defined but has no switch handler in the inspected implementation. Do not equate a constant with a capability.
3. Slot index and LBA command parameters are decoded little endian. The command header is eight signature bytes, one command byte, parameters. DA code checks MFM/FM CRC; the host encoder supplies payload only, without framing or CRC. Do not assume the selector header's trailing `cmd_checksum` is an additional FF payload requirement.
4. Data sectors read USB LBAs. Writes require prior LBA setup and an LBA inside the FAT volume. The selector attaches a FAT library to this media bridge. Therefore a firmware metadata RPC is not necessarily needed. Raw sector writes still require careful filesystem/cache coordination.
5. Slot command checks `set_slot_nr` and reports success/error. Name selection marks a pending name and initially reports success; the main loop later calls `update_slot_by_name`. Immediate command success is not proof of completed mount. Exact name/path semantics and completion criteria remain to be traced.
6. `cfg_init` probes HXCSDFE.CFG, applies HxC startup slot-zero/eject flags, and probes root AUTOBOOT.HFE. Without that image slot zero is a dummy. Native mode separately uses IMAGE_A.CFG and INIT_A.CFG startup behavior. FF.CFG documents last/static/init. These are firmware/media initialization policies, not evidence of Amiga warm-reset detection.
7. Navigation docs describe HxC selector assignment, slot cycling and both buttons returning to slot zero. They warn assignments depend on physical filesystem location. This supports a manual fallback; it does not prove a new game's entire session list can be safely created yet. Rotary/button mappings on this user's hardware remain unknown.
8. Reboot assembly uses Exec ColdReboot for version >=36 and a supervisor/ROM RESET path for older Exec. The bootblock allocates chip memory and loads a payload. This establishes existing implementation, not measured KS1.3 compatibility or boot priority.
9. Shugart signal setup lists direction, step, select, write gate, side and motor inputs, without a dedicated Amiga system-reset input. Quick Disk contains a RESET pin path for its different interface: it must not be mistaken for Amiga reset support.

## Hypotheses and unresolved questions

H1. A custom native launcher can reuse stock DA/FAT and HxC slots. Strong source basis; build and hardware interoperability untested.
H2. A game-scoped slot list can preserve expected physical disk swapping. Needs config format, atomicity, slot-count and persistence investigation.
H3. Floppy activity after reboot is distinguishable from ordinary game behavior. Unverified; no reliable detector found in inspected paths. Absence of a reset input does not establish a proof that all software-only schemes are impossible.
H4. Automatic menu boot after full power cycle is feasible with stock startup settings. Candidate; power wiring, installed version and configuration unknown.
H5. With no HDD, the internal drive will boot the launcher under KS1.3. Expected but boot ordering/priority has not been verified from authoritative Amiga documentation. Firmware image order and host boot-device priority are different layers.

## Environment and next experiments

Python 3 and arm-none-eabi-gcc found. m68k-amigaos-gcc and fs-uae not found on PATH. Native selector build not attempted: missing compiler, plus Linux x86-64 image packer portability gap. ARM compiler presence does not identify a safe firmware target. No ROM available/required for host tests.

Next: pin an isolated native toolchain and portable ADF packer; trace slot writes and mount completion; consult authoritative KS1.3 boot documentation; design reset captures comparing launcher reboot, keyboard reset, retained-power reset, complete power cycle and normal game disk activity. Only then request exact board/firmware and hardware observations when needed. No need to block documentation or host experiments on those answers.
