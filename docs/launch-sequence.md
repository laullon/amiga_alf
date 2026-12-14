# Stock FlashFloppy launch sequence — source-backed design

> Development history. For the current setup, controls and return procedure, use the [first-tester guide](first-test-guide.md).

Date: 2026-12-08. Status: design for an experiment, not a hardware-validated implementation. All FlashFloppy references below use commit `469781f68982f5d96c259f23b8869cd0776816cd`; selector references use `f7d540627eba90dba1e02778dbfdc372c70fe614`.

## Why command acceptance is not mount completion

[set_slot_nr](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/main.c#L110) validates the requested index against the **cached** slot map, changes the logical index and sets a dirty flag. [process_wdata](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/image/da.c#L508) returns that logical index and command status in DA status. It does not open the selected image there.

[image_setup_track](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/image/image.c#L338) returns true when leaving DA. [dma_rd_handle](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/floppy.c#L470) propagates this, ending `run_floppy`. The main loop cancels floppy operation, rebuilds its arena, processes dirty selection flags, and [reloads HXCSDFE.CFG on a no-button DA exit](https://github.com/keirf/flashfloppy/blob/469781f68982f5d96c259f23b8869cd0776816cd/src/main.c#L2866). The next `run_floppy` inserts the resulting slot. A status read before DA exit therefore cannot prove that the image was opened successfully.

## Route A: select a slot already in the cached configuration

1. Enter DA cylinder 255, read and verify the full eight-byte signature. Use transport timeouts and validate MFM CRC before passing payload to the codec.
2. Read a fresh baseline command counter. Serialize commands: only one outstanding command.
3. Send SELECT_IMAGE (4), with a little-endian slot number.
4. Poll status within a bounded deadline. Require the expected command counter advance (8-bit wrap), zero command status and expected logical slot. A repeated/stale status buffer is not acknowledgement. Counter ambiguity or transport failure aborts launch; blindly retransmitting can make acknowledgement ambiguous.
5. Seek back to cylinder zero to exit DA and trigger firmware selection/config processing. Stop treating DA status as available after exit.
6. Confirm the selected disk can actually be read outside DA before rebooting, where feasible. This gate still needs target transport work: game bootblocks may be non-DOS, and a single readable sector does not establish full compatibility.
7. Reboot only after the experiment's mount/readiness criterion is satisfied. Record timing and any disk-change/ready interaction. No arbitrary fixed wait is accepted as proof.

The wire format allows a 16-bit slot number, but this inspected firmware's bitmap supports slots 0..999; a syntactically valid command may be rejected.

## Route B: replace the active game's slot configuration

The reference [save_hxc_cfg_file](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/config_file.c#L350) writes modified v2 record sectors, then the bitmap, then the header/current slot. [ui_reboot](https://github.com/keirf/flashfloppy-hxc-file-selector/blob/f7d540627eba90dba1e02778dbfdc372c70fe614/fectrl.c#L306) waits one second, seeks track zero and reboots. The wait is reference behavior, not an A.L.F. reliability guarantee.

For A.L.F., prepare explicit disk identities and valid FAT cluster references; preserve slot zero; write records, map and current slot using a reviewed safe update procedure; flush/read back; exit DA to reload the configuration. **Do not combine a new config with SELECT_IMAGE using a newly assigned slot before reload:** the command checks the old cached map, and dirty selection processing can overwrite the header's new current slot. The exact combined cases require tests before use.

The existing writer is a multi-sector update, not an atomic transaction. A power cut can leave mixed records/map/header. A.L.F. currently performs no config writes. A recoverable update strategy must be designed and tested on disposable FAT images before deployment; desktop file rename alone does not establish safety for a firmware-cached config reference.

## Name selection is deferred

`update_slot_by_name` compares a prefix within the current native directory or existing HxC slot names; it does not implement a general absolute USB pathname mount API. Prefix collisions and missing names need explicit tests. Numeric slots with known config are the initial experiment route.
