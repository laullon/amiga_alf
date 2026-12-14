# Roadmap

> Development history. For the current setup, controls and return procedure, use the [first-tester guide](first-test-guide.md).

## Phase 0 — underway

- [x] Establish project and decision log.
- [x] Inspect pinned firmware and selector source.
- [x] Implement read-only catalog and DA command encoding experiments.
- [x] Establish a pinned local m68k toolchain and boot a new native UI.
- [ ] Reproduce the full reference selector build if reuse still requires it.
- [ ] Verify Amiga boot priority/KS1.3 against authoritative documentation.
- [x] Trace DA mount boundary and HXCSDFE slot/config writes in pinned source.
- [x] Add portable C payload core and bounded read-only HxC v2 inspection.
- [x] Build a standalone read-only Direct Access status test for DF0.
- [x] Confirm a valid Direct Access status on the STM32F105 Gotek with FlashFloppy 3.28.
- [x] Add an uncached boot-disk reread after issuing the Direct Access probe.
- [x] Confirm a fresh read of the same boot disk after the probe on the physical Gotek.
- [x] Confirm the status reply and boot-block reread on FlashFloppy 3.44.
- [x] Build a named-image switch test with independent target-disk verification.
- [x] Verify a different image is selected and readable on the physical Gotek.
- [x] Build and emulate the bootable target and software reset.
- [x] Verify switch followed by software reset reaches the selected ADF on hardware.
- [x] Connect the verified launch transport to the graphical menu with a known boot target.
- [x] Verify the graphical menu launches that target on hardware.
- [x] Build a graphical launcher for a curated folder of real game ADFs.
- [x] Verify a real game launches from that folder on hardware.
- [x] Prepare an ordered two-disk test with manual Gotek switching.
- [ ] Verify a game continues after changing to disk 2 on hardware.
- [x] Prepare a per-game native folder layout and launch by folder.
- [ ] Verify folder entry and the isolated disk list on the physical Gotek.
- [x] Load a separate game catalog from the USB at runtime.
- [x] Verify runtime catalog loading over Direct Access on the physical Gotek (plain and compressed startup F10 records).
- [ ] Discover and index game files without a prebuilt catalog.
- [ ] Validate image selection and recoverable config updates on disposable media.
- [x] Prepare stock FlashFloppy static startup configuration for A.L.F.
- [ ] Verify a complete power cycle opens A.L.F. after a game or disk 2 was mounted.
- [x] Build an explicit Load Startup shortcut for the STM32F105.
- [ ] Verify the warm-return shortcut and normal multidisk swaps on hardware.
- [ ] Measure reset observability; decide whether automatic return is feasible.

## Phase 1 — native vertical slice

Boot minimal launcher; read DA signature with timeout; show a small catalog; keyboard selection; acknowledged mount; reboot. Validate in emulator where DA is supported and then actual Gotek. Ordinary floppy emulation alone may not model DA.

## Phase 2 — sessions and return

Explicit multidisk mapping, physical controls, save disks, safe config updates, power-loss recovery. Test warm reset versus complete power cycle. Do not exit this phase without a recorded return-policy decision.

## Phase 3 — presentation and library manager

Joystick/mouse, search/categories, favourites/recent games, reviewed metadata sources and licenses. Measure RAM and response times on baseline hardware.

## Phase 4 — release qualification

Known MCU matrix, reproducible builds, recovery instructions, game compatibility and reset false-positive tests. Hardware flashing requires separate authorization.

## Emulator UI track — ADR 0004

- [x] Locate installed FS-UAE and prepare a provisional A500/1 MB profile.
- [x] Establish native toolchain and build ALF-UI.adf with deterministic sample data.
- [x] Boot without Workbench and exercise native key adapters and sample selection.
- [x] Verify UI boot and scripted interactions with original Kickstart 1.3 and 2.04 and 1 MB in FS-UAE.
- [x] Measure and reduce native menu redraw time on the PAL A500 emulator profile.
- [ ] Verify physical host input delivery.
- [x] Add mouse/joystick handling, empty favourites and a full-width list.
- [ ] Test physical controller delivery, large/error catalogs and graphical performance.
- [ ] Repeat on target hardware; keep Gotek integration evidence separate.

## Loading performance and 68000 assembly — ADR 0010

Startup accounting is now complete for reported 79.24-, 64.46- and 49.76-second
runs; further speed improvements remain open. The old 160-second stopwatch run
has no matching phase ledger. Follow the [assembly and hardware measurement plan](68000-assembly-plan.md).

- [x] Inspect the actual `-m68000 -Os` codec output and document helper-call/stack overhead.
- [x] Define assembly scope, ABI/memory constraints, evidence gates and review map.
- [x] Account for one complete hardware catalog load with phase timings and transaction/retry/cache counters.
- [x] Add the native C/assembly ABI and differential harness.
- [x] Implement fused MFM decode/CRC/copy and bulk command encoding in 68000 assembly.
- [ ] Validate KS1.3/2.04, 1 MB, realistic memory placement and interrupt behavior.
- [x] Record the first real-Gotek catalog workload and reconcile the timing ledger.
- [x] Integrate the bounded compressed catalog and assembler decrunch/CRC path.
- [x] Reconcile the first compressed physical startup (49.76 s, 14 verified blocks, zero transport failures).
- [ ] Qualify a preprocessed binary payload and compare complete native/hardware loading time.
- [x] Benchmark 4,096 prepared records from actual ADF sectors on KS1.3/1 MB (read-only proof: 28.797 s baseline, 24.742 s after C optimization).
- [x] Optimize cache CRC and bounded validation in C; preserve behavior with independent host/native checks.
- [x] Integrate identifier-based reuse, automatic two-bank ADF saves and F9 rebuild; pass 37 host tests plus native writes and fresh-process reload.
- [x] Measure the no-body-CRC 4,096-game cache segment on KS1.3/1 MB (20.676 s; real DA header query excluded).
- [ ] Physically qualify automatic ADF cache reuse/refresh, source IDs, game launch/return and recovery on the Gotek.
- [ ] Benchmark further MFM/block CRC loop optimizations.
- [ ] Investigate larger DA windows with rotation, bounds and memory checks before hardware testing.

The first implementation and KS1.3 full-catalog results are in the
[MFM timing report](mfm-timing-results.md). Phase/counter collection is
implemented and the ADF deployed; the first real hardware ledger is now
recorded below. Further KS2.04 testing was stopped at the user's
request in favor of the real Amiga.

The first real catalog report is 79.24 seconds, with all phase/counter totals
reconciled and no recorded transport failures. See the
[hardware interpretation](mfm-timing-results.md#first-real-amiga-catalog-result).
This closes the missing startup accounting for that run; game launch/return,
broader qualification and a genuinely fast loading time remain open.

The [completed scanner/parser update](scanner-parser-optimization.md) is now
implemented and natively checked on KS1.3: 23 host tests, complete-record
comparison, malformed helper inputs, ABI gates and full-library UI. It is
now measured at 64.46 seconds on the real Amiga against 79.24 seconds, with
unchanged counters and no recorded transport errors. The next compressed run
is recorded below; additional ROM/memory coverage and hardware game-launch/return
confirmation remain open. KS2.04 testing remains stopped at the user's request.

The [compressed catalog implementation](compressed-catalog.md) is now checked
and deployed with its matching ADF. The first physical report is 49.76 seconds,
with expected expanded/packed byte counts, 14 verified blocks and no recorded
transport failures. The generator, current tutorial and future packager use
`ALFCAT.BIN`; historical starter ZIPs remain unchanged. Menu count and game
launch/return with this build are not established by the timing screens.
The [follow-up analysis](compression-followup-analysis.md) ranks the next work
and separates host-only binary size experiments from native/hardware results.

## Saved favourites and scrolling categories — ADR 0013

- [x] Generate alphabetical genre categories with 16-bit IDs and a bounded tab viewport.
- [x] Keep ALL/FAVS pinned; pan overflow without repainting the game list.
- [x] Add stable-path ON/OFF overrides, F1 shortcut and clickable star column.
- [x] Save through a low-priority KS1.3 task with immutable snapshots and revision checks.
- [x] Show saving/saved/failure state; drain saves before launch/F9.
- [ ] Qualify background saves, input, reset/return and writable-media behavior on hardware when available.

## Readable library deployment — ADR 0016

- [x] Support readable disk filenames without enlarging runtime/catalog records.
- [x] Preserve short favourite identities during filename-only migration.
- [x] Add journaled rename/resume/rollback for installed game copies.
- [x] Add optional Python-only ADF cache prefill, checked against production C.
- [ ] Qualify the full-library prefilled ADF, physical long-name insertion and multidisk switching on the real Gotek.

## Full-catalog genres and next cache benchmark — ADR 0017

- [x] Enrich the full manifest from local bulk genre facts; retain uncertain matches in OTHER.
- [x] Repack metadata without changing launch identities/fingerprints; preserve user favourites on prefill.
- [x] Verify and install the new pair; successfully eject the USB.
- [ ] Check physical genre filtering/overflow and collect the saved-library F10 breakdown.
- [ ] Refine the 244 unresolved genre entries using reviewed metadata.
- [x] Benchmark compressed prepared-cache reads/decrunch/validation and total startup on KS1.3 before changing the deployed format.

## Saved-library hardware timing — 2026-12-13

- [x] Reconcile the complete physical startup timing page: 28.96 s / 1,448 ticks.
- [x] Trace broad setup/read scopes before attributing their costs.
- [ ] Collect the corresponding F10 transport counters and confirm the workload ID/count.
- [ ] Split setup timings before selecting a favourite/category optimization.

The [hardware ledger](hardware-results/2026-12-13-saved-library-timing.md) records
the exact result, source boundaries and next evidence gates. It does not establish
physical category browsing or game launch/return results.

## Compressed prepared ADF cache — ADR 0018

- [x] Add one current cache version with checked LZ4 block directory and raw fallback.
- [x] Preserve source-ID policy, bounded decode and inactive-bank verified saves.
- [x] Keep stack usage bounded and preference regions stable during program upgrades.
- [x] Pass small native load/save/reboot and ordinary keyboard/favourites regression.
- [x] Benchmark identical real full-catalog fixtures: 23.375 to 19.024 s on KS1.3.
- [x] Verify full C-encoder persistence and fresh-process reload.
- [x] Install the current-favourites-preserving ADF and safely eject the USB.
- [x] Reconcile both physical compressed F10 pages: 25.20 s, 2.28 s decrunch, zero transport failures.
- [ ] Qualify favourite/category interaction, game launch/swap/return and automatic C-encoder refresh/reload on hardware.
- [ ] Investigate the remaining favourite/binding setup cost after hardware confirmation.

The [compressed physical follow-up](hardware-results/2026-12-13-compressed-adf-timing.md)
records a 3.76 s / 13.0% saving. Next isolate the remaining 5.88 s setup phase;
its favourite/category attribution is still unmeasured.

## Amiga visual refresh and loading feedback — ADR 0019

The user paused further performance tuning to focus on visuals.

- [x] Add real game counts and known-total prepared-cache progress to Copper Dreams.
- [x] Retain unknown-total source import feedback without a made-up percentage.
- [x] Apply an eight-colour chrome/bevel/amber visual pass to menu, controls and dialogs.
- [x] Verify small KS1.3 input, category/favourite persistence and bounded partial redraw.
- [ ] Qualify the refreshed visuals and loading feedback on the physical Amiga.

See the [visual guide](amiga-visual-refresh.md); older full-library performance
measurements precede the extra feedback drawing and remain historical baselines.
