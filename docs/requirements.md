# Requirements and assumptions

## User requirements

- **R1.** Boot a native menu on an Amiga without an HDD.
- **R2.** Browse games, categories and favourites with keyboard, joystick and mouse.
- **R3.** Select a game and reboot into its first disk.
- **R4.** Restrict physical Gotek disk selection to the selected multidisk session where feasible.
- **R5.** Return to menu after soft or hard restart. Distinguish launcher-triggered reboot from later player reboot.
- **R6.** Preserve the existing USB collection; document steps, decisions, tests and unresolved assumptions. Ask only when blocked.
- **R7.** Initial phase-zero restriction: no hardware flashing or external repository changes without authorization. Later user-authorized firmware and GitHub work is recorded in the progress log.
- **R8.** Favor agile game selection on 68000 hardware. Automatically create/reuse/refresh prepared records in the writable boot ADF; ordinary users do not need a compiler for catalog changes or caching.
- **R9.** Normal cache reuse compares the host-generated source identifier and small metadata, retaining record bounds checks but omitting the whole-body CRC. The user accepts undetected structurally valid cache corruption and recovery by rebuild. Preserve fresh-source/transport/game validation.
- **R10.** Provide a simple forced rebuild (F9 or startup left mouse button); failed cache saves must not block a validated current library.

- **R11.** Save favourite ON/OFF overrides independently of catalog/cache IDs; preserve same-path choices through reordering, metadata edits and F9. Keep browsing responsive during saves and show pending/failure state.
- **R12.** Derive categories from all catalog genres; support more than fit on screen with pinned ALL/FAVS, mouse panning and keyboard/joystick navigation through 16-bit IDs.

## Original assumptions

For the current target and supported installation, use the [first-tester guide](first-test-guide.md). The following records the initial planning assumptions.

Kickstart 1.3; 1 MB RAM, split unknown; A500/68000/OCS; software-only; ADF; no HDD; FlashFloppy, with the read-only diagnostic tested on a user-identified STM32F105 reporting 3.28. Original discussion proposed 512 KB and Rust, but neither is a confirmed requirement. PAL 320×256 is a provisional design target; NTSC remains open.

## Acceptance gates

Phase zero: pinned source evidence, executable host experiments and explicit gaps. Native spike: reproducible boot image, input, DA signature read and selection on emulator/hardware. Launch gate: selection acknowledged, first disk mounted, reboot boots it. Session gate: physical controls expose only the intended disks, saves remain usable. Return gate: cold power cycle and warm reset separately demonstrated across games without false menu returns.

A hard reset that retains Gotek power must be tested separately from a complete power cycle. No HDD assumption avoids a priority conflict but does not prove Kickstart boot behavior.

## Quick keyboard browsing

- **R13.** Letter presses jump/cycle matching title initials inside the active list, with case-insensitive wrap and viewport reveal.
- **R14.** Space marks/unmarks a saved favourite; F is available for title jumps. Enter remains launch.
- **R15.** Either Amiga key selects another random game in the current category/FAVS without launching; suppress repeats and preserve modal/system chord behavior.
