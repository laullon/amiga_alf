# Roadmap

## Phase 0 — underway

- [x] Establish project and decision log.
- [x] Inspect pinned firmware and selector source.
- [x] Implement read-only catalog and DA command encoding experiments.
- [ ] Reproduce a native selector build using an isolated, pinned toolchain.
- [ ] Verify Amiga boot priority/KS1.3 against authoritative documentation.
- [ ] Trace DA mount completion and HXCSDFE slot/config write behavior.
- [ ] Measure reset observability; decide whether automatic return is feasible.

## Phase 1 — native vertical slice

Boot minimal launcher; read DA signature with timeout; show a small catalog; keyboard selection; acknowledged mount; reboot. Validate in emulator where DA is supported and then actual Gotek. Ordinary floppy emulation alone may not model DA.

## Phase 2 — sessions and return

Explicit multidisk mapping, physical controls, save disks, safe config updates, power-loss recovery. Test warm reset versus complete power cycle. Do not exit this phase without a recorded return-policy decision.

## Phase 3 — presentation and library manager

Joystick/mouse, search/categories, bounded artwork caching, favourites/recent games, reviewed metadata sources and licenses. Measure RAM and response times on baseline hardware.

## Phase 4 — release qualification

Known MCU matrix, reproducible builds, recovery instructions, game compatibility and reset false-positive tests. Hardware flashing requires separate authorization.
