# Progress log

## 2026-12-08 — Project start

1. Read the referenced conversation (10-turn request returned the available two turns). The recovered architecture is provisional; assistant continuation was truncated, so the current user request governs scope.
2. Inspected workspace: empty, no applicable AGENTS.md, no existing Git repository. Created project structure and documentation. No external project or repository created.
3. Retrieved read-only shallow FlashFloppy and selector clones; pinned their inspected commits in research log. Initial restricted-network download failed; an approved network retry succeeded.
4. Inspected Direct Access payload/transport, HxC initialization, startup image selection, Amiga reboot/bootblock and Gotek signal setup. Recorded source-level facts separately from hypotheses and runtime claims.
5. Chose stock-first integration and dependency-free host experiments (ADRs 0001/0002). Did not implement the earlier speculative RPC or a reset heuristic.
6. Implemented deterministic read-only ADF inventory and SET_LBA/SELECT_IMAGE payload encoding. No inferred disk groups; size anomalies flagged, not treated as content validation. No real collection, ROMs or artwork used.
7. Ran `python3 -m unittest discover -s tests -v`: **5 tests passed**. Covers known command bytes/endian layout, payload length, out-of-range rejection, deterministic scanning, symlink exclusion, size warnings, preservation of file contents and missing-root failure. These are host tests, not DA hardware tests.
8. Native build remains unattempted: Amiga cross-compiler missing, selector image packer is Linux-specific; firmware target remains unknown. Automatic warm-reset return and KS1.3 boot priority remain research gates. No flashing or external writes performed.

9. Initialized local Git repository on `main` after workspace metadata permissions required an approved retry. Files are uncommitted for review. Both upstream clones remain clean. Final test rerun: all 5 passed; Python compilation passed. CLI smoke checks: empty inventory works; invalid slot returns exit code 2 with a clear error. No native build or hardware test claimed.

Next: native build/toolchain feasibility, authoritative boot-priority evidence, slot/mount completion trace, and reset-observability experiment plan. Phase zero is underway, not complete.

## 2026-12-08 — Relocation and GitHub publication

User requested moving the project to `/Users/laullon/dev/amiga_alf` and pushing it to GitHub. Selected `laullon/amiga_alf`, private by default because visibility was unspecified. Move the entire workspace, including ignored upstream reference clones; those clones remain excluded from GitHub. Initial project files will be committed and pushed on `main`. Publication result is recorded after verification.

Relocation succeeded. All five tests passed again at the new location. Created private repository [laullon/amiga_alf](https://github.com/laullon/amiga_alf) and pushed initial commit `cc94188` to `main`; origin tracking configured. Upstream reference clones were not included.

## 2026-12-08 — Phase-zero continuation

1. Continued in the relocated project; working tree initially clean. Inspected cached-slot validation, name lookup, DA exit/remount, HxC v2 records/bitmap, selector writes and seek-before-reboot behavior at the pinned upstream revisions.
2. Recorded a concrete stock launch experiment with separate acknowledgement and mount/readiness boundaries. Identified why a newly rewritten map must not be mixed with a numeric command against the old cached map without further testing. Kept power-loss recovery and actual hardware behavior open.
3. Added a bounded, read-only HxC v2 inspector (`inspect-hxc`) supporting sparse slots and one/two drives, preserving raw name bytes and rejecting unsupported/malformed regions. Does not write config or validate clusters against the FAT volume.
4. Added the first native-side C99 source: DA command encoder and status decoder. Explicit byte access supports the intended big-endian/alignment constraints; host compilation is not target validation. Recorded ADR 0003.
5. Added six inspector tests and a native host compilation/runtime test. All 12 tests passed. C codec also passed AddressSanitizer/UndefinedBehaviorSanitizer. Fixtures are synthetic; no game data redistributed.
6. Consulted AmigaOS boot documentation; general DF0/no-HDD route has support, exact KS1.3 behavior remains open. Found ffemu cannot transfer floppy data. Docker daemon is stopped; no native cross-compiler found. No packages installed, hardware flashed or upstream source modified.
7. Added reset experiment matrix, updated README/roadmap and documented every new source, assumption and limitation. Next: choose/pin an isolated m68k toolchain and portable ADF packaging route, then implement a minimal native boot/read-signature experiment. Actual remount readiness, recoverable session writes and reset discrimination remain gates.
8. Final CLI smoke check successfully inspected a synthetic two-drive sparse-slot config. `git diff --check` passed. Prepared this increment for commit and push to the existing private `main`; no upstream repositories or hardware are changed.

## 2026-12-08 — Local emulator UI testing

User proposed using local Amiga emulation for graphical testing separately from Gotek interaction. Found FS-UAE and FS-UAE Launcher in Applications; FS-UAE metadata reports 3.2.35. Earlier PATH-only check had missed it. Checked official model/input/config documentation and standard local FS-UAE folders; no ROM found in those checked locations. Did not search unrelated personal directories or change emulator preferences.

Accepted ADR 0004: reuse the native UI with a deterministic simulated library service for emulator builds. Added an A500/1 MB provisional profile and documented launch command, input/graphics test scope and limitations. Workbench/HDD remain unnecessary. No boot image exists yet, so no UI boot was attempted. Native toolchain and image creation precede the first run; ask for ROM location only when it blocks that run. Gotek transport, session remount and reset return still need separate hardware validation.

## 2026-12-08 — First bootable native UI

1. User authorized UI implementation. Downloaded the official AmigaPorts v16.2-rc27 macOS arm64 toolchain into ignored `.local/toolchain/`. SHA-256 matched the release asset digest: `52e26c1d5162cc98557c93888742e828656258633d58d165dae357a88e204577`. Added a pinned local bootstrap script; no system packages or emulator preferences changed.
2. Implemented the sample library state model and native Intuition/graphics UI: 320×256, four bitplanes/16 colours, original logo/procedural landscape, category tabs, scrolling list, favourites, empty state and visibly simulated selection. Keyboard and mouse adapters plus port-2 joystick polling are implemented. No Gotek command is sent and no game is actually launched. Sample metadata is illustrative; favourites persist only in memory.
3. Added a no-DOS/no-Workbench assembly entry. Reused the pinned public-domain selector bootblock with attribution, removed its DOS fallback, added allocation failure handling and reserved a bounded hunk table. Recorded local COPYING and corrected earlier no-upstream-source wording. The compiler initially needed arithmetic helpers; linking libgcc resolved that without adding a C runtime startup.
4. Added an independent HUNK validator/ADF packer and normal/smoke build modes. Normal ADF is 901,120 bytes, payload 4,756 bytes, hunk allocations 4,236 bytes, SHA-256 `53fa730cdfc3a59e416988bc957d49bedb8150b05bb7ac0f479102f4fdf0cfe5`. Build output and compiler are ignored by Git. Native compilation treats warnings as errors.
5. FS-UAE 3.2.35 booted the UI using its explicit internal AROS replacement, without Workbench or HDD. Direct macOS window capture and input probes reported unavailable permissions; none were changed. Inspected read-only FS-UAE v3.2.35 source at `4ae7ddaec50b567ed80d71ffbff067cb58e945a3` to find its console diagnostic path. Startup debugger and screenshot functions are stubbed on this target. An initial guest probe without UAE diagnostic ROM was unsuitable; the separate smoke runner explicitly enables that ROM. The normal image contains no emulator calls.
6. Captured the actual live screen planes via the emulator debugger and decoded them using the UI palette. Initial interactive inspection was interrupted by emulator closure; the complete scripted run then captured all five states and exited zero: initial menu, next selection, simulated launch, empty favourites and mouse-selected row. PNG evidence is committed under `docs/screenshots/`; raw planes and transcript stay under `build/screenshots/`. This exercises native adapters, not physical host input injection.
7. AROS identifies as 20.05.2015 with ROM CRCs 3AD2601F/A63586E4. Although configured chip/slow memory is 512+512 KB, FS-UAE maps an extra 1 MB of non-autoconfig RAM for AROS. Therefore this is not minimum-RAM/KS1.3 qualification. Measured screen planes total 40,960 bytes; OS/window/font/stack overhead is not yet budgeted. Original ROM, actual controller input, frame timing, NTSC and hardware behavior remain unverified.
8. Added UI state tests (including 20,000 action invariant checks) and ADF/HUNK checksum/bounds tests. All 17 host tests pass; the full five-state native capture also passed. Rebuilt normal image afterward; its hash is unchanged. Documented ADR 0005, run commands, license provenance, test limits and remaining work in `docs/ui-prototype.md`.
9. Prepared this increment for commit/push to the existing private repository. Next: manual host keyboard/mouse/controller checks, original KS1.3 ROM validation, memory/performance profiling and richer library artwork/data. Gotek launch and reset return remain separate feasibility gates.


## 2026-12-08 — Commodore Kickstart 1.3 test

Found `kick34005.A500` in the user-supplied BIOS folder. Verified its 262,144-byte size and SHA-1 `891e9a547772fe0c6c19b610baf8bc4ea7fcb785` against FS-UAE's published A500 ROM identity. The emulator loaded the supplied file directly and reported CRC32 `C4F0F55F`. The ROM stayed on the mounted volume.

Added the optional `--kickstart` argument to the existing smoke runner. It stores captures separately from AROS results. All five scripted UI states completed in FS-UAE 3.2.35 with the original ROM and an A500 profile of 512 KiB chip plus 512 KiB slow RAM. Visually inspected the frames. The native UI and ADF needed no changes. All 17 host tests passed. Opened the regular ADF with the same ROM for hands-on testing. The smoke run used UAE's diagnostic extension for frame capture. Physical input and actual Amiga/Gotek behavior are pending.

## 2026-12-08 — Keep Kickstart local

The user asked to keep Kickstart out of GitHub. At the time, FS-UAE read the ROM directly from the mounted `ArcadeBackup` network share. Checked tracked files and reachable Git history, and added ignore patterns for ROM filenames and a local `Kickstarts/` directory.

`ArcadeBackup` is a remote SMB share. Copied the verified ROM to `.local/roms/kick34005.A500` on the Mac and confirmed Git ignores it. The five scripted FS-UAE checks passed with the local copy.

## 2026-12-08 — Library UI design pass

Focused on the native menu while the user's game collection is unavailable. Reworked the 16-colour layout around a six-row list, filter tabs, a scrollbar, a larger preview and a control legend. Drew original procedural illustrations in four themes using the same palette as the menu. Kept the sample catalog and simulated launch flow. The list now scrolls only when selection moves past a visible edge, and mouse hit areas follow the drawn controls.

Built the ADF with the pinned compiler. All 17 host tests passed, including scroll and favourite viewport checks. Inspected six live FS-UAE captures under the local Kickstart 1.3 ROM and 1 MB A500 profile. The normal ADF has a payload of 6,540 bytes and allocates 5,992 bytes for executable hunks. Real input delivery and physical Amiga rendering performance remain unmeasured.

## 2026-12-08 — Smaller font and targeted redraw

User reported that the screen repainted on each selection and the font was too large. Replaced the eight-pixel Topaz character advance with an original six-pixel bitmap font for menu text. Split screen rendering into static chrome, rows, tabs and preview. Selection redraws the two affected rows and swaps in a card composed in a 9,280-byte chip RAM buffer. List changes and dismissal of the simulated launch dialog restore the regions they affect. Height and layout still fit the 320×256 screen.

The native smoke run passed eight states on Commodore Kickstart 1.3. Pixel checks confirmed the expected selection and favourite regions and exact dialog restoration. The 17 host tests passed. AROS initially stalled with the manually allocated planar preview buffer. The final build draws the card directly on graphics versions 39 and above, and all eight AROS checks passed as well. Rebuilt the regular ADF with an 8,908-byte payload and 8,624 bytes of hunk allocation. Rendering performance on physical hardware is unmeasured.

## 2026-12-08 — Faster menu and Kickstart 2.04

Verified the 512 KiB Commodore Kickstart 2.04 rev 37.175 ROM against the documented SHA-1, copied it into the ignored local ROM directory and tested it on the same PAL A500 profile as Kickstart 1.3. The run and smoke tools now default to the local Kickstart 1.3 ROM and accept the local 2.04 ROM by path. Retired AROS from the active workflow. Both ROMs remain local.

Reused the original illustration code in a desktop rasterizer and packed the bitplanes in the ADF. The UI expands preview and row tiles into chip RAM once, transfers the relevant tiles by blitter during navigation, and waits directly for keyboard and mouse port signals. A low-priority vertical blank server maintains joystick cadence. The first menu costs more work to prepare, and the caches consume 80,384 extra bytes of chip RAM. A single decode buffer and direct row rendering provide allocation fallbacks.

The previous redraw on Kickstart 1.3 took about 344 ms for the scripted one-row move and 159 ms for the scripted scroll. The revised path measured 18.4 ms and 37.0 ms respectively. The same final cases took 16.0 ms and 30.1 ms on Kickstart 2.04. Earlier CIA-B readings were inconsistent, so the recorded comparison uses the video-beam and vertical blank count across the same scripted operations through blitter completion. The first menu preparation measured about 547 ms before and 872 ms after on 1.3, excluding disk load. These measurements are from FS-UAE, without physical input or display latency. All 18 host tests and eight scripted states on each ROM passed.

## 2026-12-09 — Full-width launcher and Gotek test disk

1. Removed gameplay screenshot import, the procedural preview and the preview cache after the user reviewed the UI. Expanded the sample list and moved genre, year and disks into its rows. The eight colours now use three bitplanes. Updated the repository captures to show the current layout. The ROMs remain local.
2. On FS-UAE 3.2.35 with a 1 MB PAL A500, both Kickstart 1.3 and 2.04 passed all eight UI states and the pixel-region checks. Visible selection redraw took 9.856 ms / 8.000 ms. Viewport redraw took 25.472 ms / 22.336 ms. These are emulated timings.
3. Added a standalone read-only DF0 diagnostic with a cylinder-zero boot and pre-seek check, IBM MFM status read at cylinder 255, CRC and signature validation, and cleanup back to track zero. The initial text capture showed clipped labels. Set an explicit 8-pixel Topaz font, shortened the labels and verified both screens displayed correctly. Both ROMs reached the expected raw-read timeout and returned to the results screen with an ordinary emulated ADF.
4. All 18 host tests passed, including synthetic DA track success, wrong sector and signature, bad CRCs, truncation and recovery on the next good sector. The hardware disk was copied to the root of the user-selected USB and its SHA-256 verified byte for byte: `87d44e02a869bcc9a5d8babe530ca7850c6975405e11c2ca52bcd553b9705bdc`.
5. Recorded STM32F105 from the user. FlashFloppy v3.44 status framing was checked in the tagged source, and installed firmware remains unconfirmed. No firmware or configuration changes were made. Next gate is a physical result from the user, including the reported version, followed by separate readiness, slot-switch and reset experiments.

## 2026-12-09 — First hardware pass

The user booted the diagnostic on the real Amiga and reported FlashFloppy 3.28, current slot 7 and 8 data sectors on the STM32F105 Gotek. This passes the read-only Direct Access gate. Image mounting, multidisk sessions and reset behavior still need physical verification.

The user also reported difficulty updating to 3.44. The file previously seen on the USB root was `flashfloppy-3.44.upd`, the universal package. An older bootloader on an STM32F105 may require the legacy `FF_Gotek-*.upd` from the official release. The installed bootloader revision and any update error are unknown. [FlashFloppy firmware update guide](https://github.com/keirf/flashfloppy/wiki/Firmware-Update) · [FlashFloppy 3.44 README](https://github.com/keirf/flashfloppy/blob/v3.44/README)

## 2026-12-09 — Verify the boot disk after Direct Access

The user reported completing the firmware update. The revised diagnostic clears the trackdisk cache before reading the 1 KiB boot block on both sides of the probe. It compares the bytes and displays the disk-read result separately from the firmware status. This measures returning to the same image before attempting any slot-change command. The direct access operation remains read-only.

FS-UAE with Kickstart 1.3 and 2.04 gave the expected no-reply result on an ordinary emulated disk and successfully reread the same boot block. The test image SHA-256 is `7061910671011dbd4388f9cabfe97fb8ae6dd58c5a73e908b1dbd0c3c3f23aaf`. The updated firmware string and first physical reread are pending. [CMD_CLEAR Autodoc](https://d0.se/autodocs/trackdisk.device/CMD_CLEAR)

The user then reported `PASS: Boot disk readable again` on the physical Amiga, confirming the fresh read matched the original boot block. Only the disk-reread result was reported for this run. The separate Direct Access result and updated firmware version are still pending.

## 2026-12-09 — FlashFloppy 3.44 pass and image-switch test

The user confirmed `PASS: Direct Access replied` with FlashFloppy 3.44, in addition to the prior boot-disk reread pass from the same run. This closes the physical status-and-return check for this Gotek.

Built a separate swap diagnostic targeting the synthetic uppercase short filename `ALFTGT.ADF`. The Amiga confirms valid Direct Access status before transmitting one named-sector-zero command. It then verifies acknowledgement and uncached target-sector data independently. Retained the read-only diagnostic as the default Gotek test. All 18 host tests passed, including a fixed command/CRC vector. The swap build on both Kickstarts skipped transmission when no Direct Access status was available in FS-UAE and reread the original disk. Both 880 KiB ADFs were built locally. First physical command acceptance and target mount are pending.

## 2026-12-09 — Physical image switch and boot experiment

The user reported `PASS: ALFTGT.ADF mounted` on the real Amiga after the named-image switch. Matching target bytes establish mount readiness. The user's report did not include the separate acknowledgement line.

Built `ALF-GOTEK-BOOT.adf` and `ALFBOOT.ADF` for the next physical check. The test only resets after it reads the matching target marker. After reboot, booting the target itself displays the pass screen. Tested actual software reset to the mounted target with both local Kickstarts in FS-UAE, inspected the word-aligned RESET/JMP machine instructions, and checked that a plain ADF without a DA reply skips the reset. All 18 host tests passed. First physical switch-and-reboot result remains pending.

## 2026-12-09 — Real boot pass and graphical launch

The user reported `PASS: Booted ALFBOOT.ADF` on the real Amiga. The standalone flow selected a second disk, verified its mount and rebooted into its program using stock FlashFloppy 3.44.

Added `ALF-GOTEK-LAUNCHER.adf` with the native compact menu and a single **Boot test ADF** entry. Enter, Play or joystick fire opens the same real launch path. Failure leaves the UI available. Success uses the same reset delay as the standalone test after verifying the target sector. The launcher continues to use the physically tested `ALFBOOT.ADF` as the fixture. The immediate next physical check is the same boot pass initiated from this graphical menu. Game catalog integration remains independent of the tested transport.

The user requested the same USB handoff for future hardware builds: copy the required images, verify them, eject the stick, then provide the test steps. Verified the graphical launcher and its existing boot target byte for byte and ejected `AMIGA_GOTEK`.

## 2026-12-09 — Graphical launch pass and first real games

The user confirmed `PASS: Booted ALFBOOT.ADF` after launching from the graphical menu on their Amiga. They requested a small real-game test folder. Copied three private ADFs from the stick's `top` directory to `ALFTEST`. Chose International Karate +, Lotus Turbo Challenge 2, and R-Type for three distinct genres and valid single-disk boot blocks.

Added the small local catalog input and cylinder-zero CRC-32 verification. Built `ALFGAMES.ADF` and linked it to the three copied filenames. The source library files were left in place. Host CRC vectors passed, and the graphical test selected a game and recovered from the expected no-reply condition on both Kickstarts. Verified all four deployed ADFs byte for byte and ejected `AMIGA_GOTEK`. The first physical launch of a real game is pending.

## 2026-12-09 — Two-disk game trial

The user reported that the real-game launcher worked and requested a multidisk test. Selected the two Turrican II images already paired in their `top` directory and copied them to `ALFMULTI` under short names in disk order. Built one launcher entry that verifies and starts disk 1. The test uses FlashFloppy's native controls for the in-game swap, matching the original interaction design.

The catalog now accepts an explicit ordered set and only expects a boot block on the first disk. Added a 2-disk hint and the underscore glyph for the rendered filename. All 20 host tests passed. Both Kickstart smoke runs exercised the multidisk menu and recovered from the expected no-reply condition. Physical continuation after the disk-2 swap is the remaining check.

## 2026-12-09 — Mixed catalog and alternate two-disk game

The user reported that Turrican II failed without specifying the failure stage and requested a different multidisk game alongside single-disk titles. The two Another World files in `top` were matched byte for byte to the two disks of one labeled release in the USB library. Used the existing ordered-catalog builder for that pair and the three single-disk copies from `ALFTEST`. Kept both earlier folders available. The mixed catalog boots from `ALFMIX/ALFGAMES.ADF`.

All 20 host tests passed. FS-UAE on Kickstart 1.3 and 2.04 displayed the mixed catalog and exercised the no-reply path after selecting Another World. The longer boot payload crosses cylinder zero, and both runs returned to the original menu after the DF0 probe. Verified all six deployed ADFs and ejected the stick. The real disk-2 swap remains to be tested.

## 2026-12-09 — Keep the physical selector with the current game

The user reported that the mixed build worked and asked for the Gotek selector to show the current game's disks instead of the flat multi-game folder. Inspected FlashFloppy 3.44's stock name lookup, directory entry handling and automatic insertion. Prepared `ALFPLAY` with one subfolder per game and kept the earlier test folders available. The catalog can now target a subfolder and verify its first disk before rebooting. The existing firmware configuration remains appropriate for the test. The standard parent directory entry remains available for leaving the game folder.

All 21 host tests passed, including validation of a folder target and its boot image order. The selected-game screen and no-reply fallback passed in FS-UAE on Kickstart 1.3 and 2.04. Firmware folder entry and post-reboot selector scope need a real Gotek run.

Verified the launcher and all five copied ADFs on the USB. Checked that every game folder contains exactly its declared disk images in the visible selector entries, then safely ejected the stick.

The user said the per-game selector was much better. Keep the game-scoped disk list as the intended launcher behavior. Exact in-game swap and single-disk check results remain to be recorded.

## 2026-12-09 — Load an external game catalog

The user requested a separate catalog file. Added a reusable `ALFRUN.ADF` with no embedded games and a readable `ALFCAT.TXT` generated from the existing local catalog. The launcher reads the file via stock Direct Access and a bounded FAT32 reader. Titles and order can be changed in the text file. The per-game selector and boot-disk verification still use the recorded folder and checksum.

Confirmed the user's USB layout is MBR/FAT32 with 512-byte blocks. All 22 host tests passed. Both local Kickstarts loaded the smoke fixture and handled the expected emulator no-reply path. Verified the physical copies of `ALFCAT.TXT` and `ALFPLAY/ALFRUN.ADF` and ejected the stick. The real Gotek read of the catalog is pending.

## 2026-12-09 — 50-game speed test

The user reported that the external catalog looked OK and requested 50 games for a speed test. Increased the runtime limit to 64 entries and 4 KiB and added selectable root catalog names so the 50-game trial can coexist with the original. The hardware menu has no favourites bitmask above 32 entries. The 50-title catalog is 2,090 bytes. It contains validated ADFs copied into 50 game folders, including the two disks for Another World.

All 22 host tests passed. Cycle-exact PAL FS-UAE reached the last title on both Kickstarts. Measured selection redraw at 28.6 ms / 25.4 ms and one-row viewport scroll at 69.9 ms / 64.1 ms on Kickstart 1.3 / 2.04. These figures exclude USB load time. Verified the copied games, `ALFSPEED.TXT`, and `ALFSPEED/ALFRUN.ADF`, then ejected the stick. The real-machine load and scroll timings are pending.

## 2026-12-09 — Shorter seek interval for the catalog

The user observed that the 50-game launcher spends time stepping to cylinder 255 and back, while Direct Access itself was quick enough. Confirmed the source waits one VBlank per pulse, about 5.1 seconds per PAL seek. Built a separate `ALFFAST.ADF` that counts scanlines for roughly 4.1 ms between catalog-startup steps. Retained the original ADF for comparison and kept the existing game launch timing.

All 22 host tests passed. The cycle-exact PAL FS-UAE probe took 10.04 seconds with the baseline and 4.75 seconds with the fast build on Kickstart 1.3. The fast probe also ran on Kickstart 2.04 in 4.61 seconds. Captured menus from the two Kickstart 1.3 runs matched. Physical seek timing with `ALFFAST.ADF` remains to be checked.

## 2026-12-09 — On-screen catalog timing

The user requested a timer and connected the USB stick. Timed the two seeks and Direct Access separately, and displayed the full catalog probe duration alongside them. Reused the launcher VBlank counter and the system frequency on Kickstart 1.3 and 2.04.

All 22 host tests passed. Checked slow and fast timer displays on Kickstart 1.3 and the fast build on Kickstart 2.04. Verified both ADF copies against the same 50-game catalog in `ALFSPEED` and ejected the stick. The physical timings are pending.

On the real Gotek, the user reported 5.10 seconds to track 255, 6.26 seconds in Direct Access, and 5.10 seconds back to track zero. That is 10.20 seconds of seeking in a 16.46-second phase sum, consistent with the original frame-paced build. The displayed total and fast-build timings are pending.

The fast-seek hardware run measured 1.12 seconds to track 255, 6.22 seconds in Direct Access, 1.12 seconds back to track zero, and 9.78 seconds total. The seeks fell from 10.20 to 2.24 seconds combined, saving 7.96 seconds. Direct Access differed by 0.04 seconds between the two runs.

## 2026-12-09 — Fix the corrupted Gemini Wing row

The Amiga photo showed a blank row and question marks where Gemini Wing belongs, plus text past the right edge of the list. The local copy of the deployed catalog contains the correct `Gemini Wing` and `GEMINI.ADF` fields. On the same viewport in Kickstart 1.3, the old launcher displayed Scramble Spirits in that row. A debugger memory capture found both parsed records intact, but the live menu index for row 14 had changed from 14 to 46. A write watchpoint traced the change to Exec's `Signal` writing the pending signal mask into launcher data.

The VBlank handler left its interrupt data pointer in A1 when calling `Signal`. The Kickstart 1.3 NDK register definition (`ndk/lib/fd13/exec_lib.fd`, `Signal(task,signalSet)(a1,d0)`) specifies the task pointer in A1 and the signal mask in D0. The handler now puts the real task pointer in A1 after loading the mask. VBlank drives both the timer and joystick polling. The smoke test now checks that the launcher task actually receives the signal and captures the viewport from the photo. The new check failed on the old assembly, then passed with the fix.

The 50-game smoke run showed `Gemini Wing` and `GEMINI.ADF` between Football Manager and Golden Axe on both local Kickstarts. Kickstart 1.3 also passed the standard selection, dialog and favourites smoke checks. All 22 host tests passed. The emulator used an embedded copy of the test catalog to exercise the renderer, so the real Gotek startup and the menu on the CRT still need a physical check.

The fast-seek hardware build is staged locally as `ALFFIX.ADF` (SHA-256 `6ec5de6513af28e43139a35c0d5f2e4ea587a1ddec8ad1767ab224abee287851`). It expects the existing `ALFSPEED.TXT` in the USB root. Deploy it alongside the previous ADFs in `ALFSPEED`. Scroll down to Hybris and back up to Golden Axe to check Gemini Wing's row and the right edge of the list.

## 2026-12-09 — Power-on startup and a warm-return shortcut

Confirmed in the FlashFloppy 3.44 source that native static startup reads a root-relative path from the active config directory's `INIT_A.CFG` and initializes `IMAGE_A.CFG` from it. Kept the launcher beside the game folders so Direct Access still finds them by name. Staged the known corrected ADF as `ALFSPEED/ALF.ADF` with example startup settings. The ADF matches `ALFFIX.ADF` byte for byte and still reads `ALFSPEED.TXT`. The USB stick was absent, so the existing USB setup has not been inspected or updated for this trial. [Boot and return guide](boot-and-return.md)

Verified that v3.44 has a native Eject Menu but no startup-image shortcut. Added an experimental **Load Startup** action in a source patch against commit `830edcda740a1582d3dc76e0ee774b71ad400053`. The action is explicit so normal game activity never triggers it. It uses the stock startup sequence after the game's image has been ejected. It can be followed by Ctrl–Amiga–Amiga to return to the launcher without browsing the game library. Automatic keyboard-only return remains open.

The local ARM GCC 15.2 build stopped on an existing warning in the upstream USB host code. ARM GCC 10.3.1 built the STM32F105 Shugart application without suppressing warnings. A host check of the actual eject-menu construction passed all 24 native/HxC, startup-mode, eject and clipboard combinations. The raw firmware image is 86,392 bytes and stays in the ignored build directory. It has not been installed or copied to the USB. Hardware validation will start with the stock power-on path.

## 2026-12-09 — Stock startup setup installed on the test USB

On `AMIGA_GOTEK`, found the active config at the root and confirmed that all 50 catalog entries had their first ADF in `ALFSPEED`. Backed up the original `FF.CFG` and `IMAGE_A.CFG` locally. Set `nav-mode = native`, `image-on-startup = static` and `ejected-on-startup = no` in the existing `FF.CFG`, preserving its other lines and CRLF endings.

Installed root `INIT_A.CFG` pointing to `ALFSPEED/ALF.ADF` and copied the previously verified render-fix ADF under that name. Verified all three deployed files byte for byte, confirmed `IMAGE_A.CFG` still held the previous game selection before the first boot, and ejected the stick. The power-on test now starts with a real prior game selection, `ALFSPEED/HYBRIS/HYBRIS.ADF`. The Gotek is still on its stock firmware. Physical cold-start and warm-return results are pending.

## 2026-12-09 — Use fast seeks when starting a game

The user reported that the startup setup worked and that **STARTING GAME** still showed the long seeks. Confirmed the fast build used the scanline-paced STEP interval for catalog reads and a video frame per STEP for game launches. Both paths now use the same interval in the fast build. The selected-image mount wait, cylinder-zero CRC check and reboot sequence retain their existing timing.

Added a Play action to the catalog timing run. The emulated launch probe fell from 10.61 to 5.32 seconds on Kickstart 1.3 and took 5.05 seconds on Kickstart 2.04 with the fast build. All three emulator runs verified the original boot block after the expected no-reply condition and restored the list after dismissing the error. All 22 host tests passed. A successful fast game mount still needs the real Gotek.

Staged the updated boot image at `build/fast-launch/ALFSPEED/ALF.ADF` (SHA-256 `f006783232adc912192e8cf879c92a972df1509565134d036d7329a5baa161ec`). The stock startup settings already point to that USB path. The stick was absent, so the file copy and hardware check are pending.

## 2026-12-09 — Address code review findings

Game launch verification now checks the first cylinder and a second CRC-32 from a sector selected to distinguish the boot disk from other declared boot disks and disks in its game folder. The catalog generator rejects indistinguishable disks and game folders containing unlisted FlashFloppy-selectable images or subfolders. It writes the extended `ALF2` catalog; the runtime accepts old `ALF1` syntax for parsing but asks the user to rebuild any catalog that lacks the new disk-specific sample.

Built A.L.F. ADFs now carry a fixed identity marker in unused boot-sector padding. The launcher checks it during its normal boot-block read and after a failed switch, without adding a seek before Direct Access. If another disk remains mounted, Play is blocked and the dialog directs the user to **Load Startup** or to mount A.L.F. The catalog reader now reports an exhausted root scan separately from a missing file. The bootblock validates the full payload read, retries three times, stops the motor and frees the buffer before returning an error to Kickstart.

Added regression coverage for ALF2 parsing and generation, an entry beyond the 128-sector FAT32 root-scan limit, selectable files and subfolders, macOS resource files, disk identity markers, and disks that share cylinder zero. All 25 host tests passed. The fast launcher built as `build/ALFFAST.adf` (SHA-256 `4cbb81cf633563966cbc1f525504650b9c913201dd93f67e9ddfe7966bf559a9`). FS-UAE catalog navigation and failed-launch recovery smoke checks passed on Kickstart 1.3 and 2.04. The boot-target smoke passed twice on Kickstart 1.3. On Kickstart 2.04, the emulator reached the boot smoke breakpoint, but its memory-dump command failed before the second checkpoint could be captured.

The USB is not mounted at `/Volumes/AMIGA_GOTEK`, so the ALF2 catalog has not been generated from the real game files and no updated ADF was copied to the stick. The current hardware setup needs the new launcher ADF and an ALF2 catalog before the five fixes can be checked on the Gotek. Persistent read-failure recovery in the assembly bootblock also remains a hardware fault-injection check; the emulator verified successful boot only.

## 2026-12-09 — Pack the Load Startup firmware for USB update

Rebuilt the STM32F105 application with GNU Arm Embedded Toolchain 10.3.1 from the tagged v3.44 commit and the recorded menu patch. Compared the clean build with the earlier prototype and found differences only in FlashFloppy's embedded build timestamp. Checked that the binary contains `3.44-alf1` and **Load Startup**.

Used the tagged FlashFloppy packer to generate the legacy STM32F105 USB update, `FF_Gotek-3.44-alf1.upd` (86,396 bytes, SHA-256 `85108b6354e8d650bd02310cba7ffcf38817291b906da471f12092044736aa83`). The legacy format covers the Gotek even if it has an older bootloader. The upstream verifier passed, and independently checking the payload bytes and CRC-16 gave the same result. The upstream verifier rejected a deliberately corrupted copy. The package is local and awaiting a physical test. [Build and update procedure](../firmware/README.md)

## 2026-12-09 — Stage Load Startup and the faster launcher on the test USB

On `AMIGA_GOTEK`, moved the two stock v3.44 update packages and their macOS metadata into `FFBACKUP/STOCK344`. Verified the archived files and saved another local copy of them and the previous ADF. Copied the verified `FF_Gotek-3.44-alf1.upd` into the USB root and replaced `ALFSPEED/ALF.ADF` with the faster game-launch build. Compared both deployed files byte for byte and verified the config and catalog contents. Removed the macOS metadata file generated for the new update so the USB root held one `.upd` file. Safely ejected the stick. The Gotek firmware installation, fast game launch, and explicit warm return are pending physical tests.

## 2026-12-09 — Markdown cleanup and code documentation

Checked all 23 tracked Markdown files for balanced code fences, control characters, local link targets and whitespace. Converted the requirements into a real Markdown list, consolidated the decision index, repaired the interrupted progress list and replaced a bare repository URL with a named link. Normalized trailing whitespace and final newlines. Updated the root README for the existing firmware patch and ALF2 catalog requirement.

Added a source walkthrough in `amiga/README.md` and comments at the hardware handoff, launch verification, disk identity, FAT bounds, catalog API, UI model/redraw, MFM decoding and boot retry boundaries. Added host-tool docstrings explaining ADF packaging, selectable directory entries and disk fingerprint selection. These edits explain the current behavior without changing executable logic. Checked local Markdown links and fences and ran `git diff --check`; no rebuild or hardware retest was needed for documentation changes.

## 2026-12-09 — Prepare first-tester documentation

Rewrote the root README around the experimental preview, a prominent use-at-your-own-risk notice, supported target, current behavior and release limitations. Added `docs/first-test-guide.md` covering a complete USB layout, local JSON manifest, ALF2 generation, runtime ADF build/copy, static startup configuration, optional STM32F105 Load Startup firmware, everyday use, troubleshooting, rollback and test reports. Expanded firmware build prerequisites and packer environment instructions. Verified the upstream USB application update procedure against the FlashFloppy firmware update wiki.

The guide uses `ALF/ALF.ADF` and root `ALFCAT.TXT` consistently and explains the older ALFSPEED development layout. It distinguishes stock firmware from the optional custom menu, and simulated/smoke builds from runtime images. No release, firmware flash or USB changes were made. Public packaging, A.L.F.'s license decision and the latest review fixes' full hardware retest remain release gates.

## 2026-12-09 — Adopt the project license

Selected GPLv3 only (`GPL-3.0-only`) for A.L.F.'s original code, tools, firmware patch contributions and documentation, at the user's request to choose a license. Added the complete official GNU license text as `LICENSE`, updated the README and recorded copyright, distribution expectations and third-party boundaries in `docs/licensing.md`. The existing bootloader and its modifications retain their public-domain/Unlicense notice. FlashFloppy, compiler runtime and other upstream components retain their own applicable terms.

The choice permits commercial use while requiring distributed covered derivatives and binaries to retain the GPL source obligations. This resolves the pending A.L.F. license decision; release packaging still needs corresponding source, dependency notices and hardware qualification. No executable behavior changed.

## 2026-12-09 — Assemble the first starter ZIP

Prepared a ready-to-copy USB layout with ALF/ALF.ADF, root ALFCAT.TXT, static startup configuration and two original game downloads: Solid Gold 1.0 from Aminet and Trap Runner 1.2 from Retroguru. Recorded exact URLs, hashes and redistribution evidence in docs/starter-games.md. Solid Gold's original readme and complete source accompany the pack. Trap Runner's April 2019 public-domain release announcement and official download page are linked in the provenance notes; the old source archive URL currently returns 404. Excluded Sqrxz because its freeware notice requires written redistribution permission.

Added a local packager that validates input hashes and boot checksums, generates an ALF2 catalog against the shipped bytes, includes project and patched firmware sources, carries third-party notices, and verifies all archived files. Kept the optional STM32F105 application update outside USBROOT so installing the library does not trigger a firmware update. Added the upstream Unlicense as an alternative for A.L.F.'s own firmware patch contributions because FlashFloppy includes a USB component restricted to ST devices; project GPL terms do not replace that component's conditions.

The starter uses stock FlashFloppy 3.44 or the optional 3.44-alf1 application. It contains no ROMs or private library content. Real Gotek testing of the latest launcher and these two games remains a tester gate; neither a successful launch nor complete gameplay is claimed from file validation alone.

## 2026-12-10 — Restore the original UI and consolidate builds

Restored the original library layout in the official runtime: ALL/ACTION/RACING/FAVS tabs, genre/year/disk columns, compact font, session favourites and selective row redraws. Removed transport timings from the user screen. Added optional ALF3 metadata to the desktop generator and native parser; ALF2 still loads with placeholders and ALF1 still requires regeneration. Increased the bounded catalog buffer to 8 KiB and replaced the favourite bitmask with a per-game snapshot so all 64 entries are safe.

Consolidated builds into official ALF.adf and the shared emulator variant. Removed standalone Gotek diagnostics, swap/boot-marker fixtures, embedded catalogs, slow/fast comparison editions, timing screens and obsolete host HxC/protocol experiments. Moved the retained production transport and reboot code into amiga/flashfloppy. Emulator fixtures now live in emulator/catalog.txt; emulator smoke and no-DA checks remain available. Host regressions cover only the retained production components.

Both original-layout emulator runs passed eight native bitplane checkpoints and selective repaint checks on Kickstart 1.3 and 2.04. Measured selection redraw at 9.79 ms / 8.00 ms respectively in those runs. Updated tutorial, architecture, source walkthrough and packaging for ALF.adf and ALF3. Both emulator no-DA launch checks also passed, verifying a fresh boot read, no selection command and exact menu restoration after dismissal. Twelve retained host regressions passed, including ALF3 metadata validation, ALF2 compatibility and favourites for game 64. Physical transport success and the updated runtime still need an Amiga/Gotek check.


On the connected AMIGA_GOTEK test stick, validated all 50 existing game entries and generated a 3,244-byte ALF3 catalog. Optional genre/year metadata was not invented; these entries use UNKNOWN and no year. Backed up the old launcher and ALF1 catalog locally, copied the catalog-specific official build to ALFSPEED/ALF.ADF and the new catalog to root ALFSPEED.TXT, compared both copies byte for byte, and safely ejected disk16. The deployed ADF SHA-256 is 3119c2e2c771df2d760bab09c2a96f4ceaeb49d85b6445750f648f2c04340579; no firmware update was copied. Restored the default ALFCAT.TXT build locally for the updated starter ZIP.

## 2026-12-10 — Keep a single pre-release catalog format

Removed ALF1/ALF2 compatibility at the user's request: no public release exists, so there is no installed-format contract to preserve. ALF3 is now the sole accepted header and record layout, with mandatory disk fingerprints and UI fields. Removed version dispatch, legacy placeholder initialization and the UI's obsolete missing-sample migration message. Updated fixtures and current documentation. Earlier progress entries retain the historical decisions they recorded.

All 12 host regressions passed, the official and emulator builds compiled, and the Kickstart 1.3 bitplane smoke passed all eight checkpoints. The runtime now always checks both mandatory disk fingerprints. Refreshed the starter preview archive with the single-format build. The USB remains ejected; no additional hardware copy was performed.

## 2026-12-10 — Copper Dreams loading splash

Implemented an original large pixel A.L.F. logo with animated teal/purple/blue Copper bands and a horizontally scrolling greetings message. The UI attaches a user Copper list at startup; the existing VBlank handler preserves registers and updates pre-bound Copper data and an eight-row text strip without OS calls, allocation, CIA timers or new DMA activity. This permits motion during synchronous catalog reads. Task-context status messages distinguish opening USB, reading the game list and preparing the library. The list and temporary strip are detached/freed before the original menu and palette are restored.

Added an emulator-only held preview dismissed by Enter/Space/click. Normal emulator fixtures simulate six seconds of loading; hardware does not wait artificially. The smoke runner now captures the native splash bitplanes and exact per-line Copper colours at two times, verifies both palette and scroller changes, and then checks normal UI repaint behavior. Fixed its long debugger-command paths by staging dumps under a short temporary directory. The starter release ZIP is intentionally unchanged.

All 12 host regressions passed. The native motion captures and normal UI checks passed on Kickstart 1.3 and 2.04; the final 2.04 run also verified the real no-DA launch failure and boot-disk reread. The recorded screenshot was decoded from live bitplanes and the captured Copper palette, not a mockup. The starter ZIP hash remains 8df935f376b6bb30d38e17654a36eebe361bc19dcc7705ddea4b94e72999802a. Physical loading and timing still need hardware verification.

## 2026-12-10 — Deploy Copper Dreams and remove obsolete USB tests

Installed the catalog-specific Copper Dreams build at ALFSPEED/ALF.ADF on AMIGA_GOTEK, preserving the existing ALF3 catalog and startup configuration. Verified the ADF copy byte for byte (SHA-256 893b787b375ba1321cc5031e43322eff3b20db9c180b808c323dcc8db7ea1609).

Backed up the prior launcher, 15 explicitly identified obsolete A.L.F. test images, their metadata companions, the obsolete ALFCAT.TXT test catalog and active configuration locally before mutation. Removed only those old test files. macOS automatically removed some AppleDouble companions with their data files; remaining backed-up companions were cleaned separately. Kept all game directories and all 66 game ADF copies in the A.L.F. folders, including copies from the old test layouts. Verified readability of those copies and all 50 active catalog disk fingerprints. The broader library directories were not modified. Configuration and active catalog remained byte-for-byte unchanged. Safely ejected disk16 and confirmed the mount disappeared.

The real-machine check is now pending: power-on splash motion during USB/catalog reads, transition to the 50-game list, normal navigation/favourites, a real game launch and Load Startup return. Starter ZIP was not rebuilt.

## 2026-12-10 — Fix loading slowdown with the splash active

The user reported slower catalog reading and game start after the splash deployment. The fast seek branch had not been lost. Isolated PAL A500/Kickstart 1.3 measurements exposed a pacing regression: 255 waits took 3,096.32 ms with the splash active versus 1,115.84 ms without it. The wait counted CPU-observed scanline changes, so interrupt work was added to the intended delay. The bitwise first-cylinder CRC cost another 1,208.06 ms during successful media verification. Existing no-DA launch measurements changed very little after adding the splash, so that path did not establish a splash-related game-launch regression.

Changed pacing to count elapsed beam lines across interrupts with a conservative wrap allowance and roughly 4 ms minimum interval. Prepared Copper band frames and eight scroller alignments once outside the IRQ; reused colour phases and used aligned longword copies when possible. The additional temporary public tables occupy 30 KiB and are freed with the splash. Replaced the bitwise CRC-32 loop with a 1 KiB reflected-IEEE table, preserving fingerprints and both disk verification reads.

The optimized 1.3 run measured 1,216.06 ms for 255 waits with animation, 1,084.80 ms without animation, and 223.87 ms for the same cylinder CRC. The expected no-DA launch path remained about 4.79 seconds; the emulator cannot measure positive Gotek mount/USB performance. Added smoke performance checkpoints and fixed-profile budgets, plus a native-vs-zlib regression over multiple lengths and unaligned inputs. All 13 host tests passed; splash motion, menu restoration and negative launch handling passed. Actual catalog and game-start timings still require the real Amiga. The release ZIP remains unchanged.

The optimized Kickstart 2.04 run also passed all motion, UI, negative transport and performance-budget checks: 1,236.67 ms for animated pacing, 1,095.04 ms idle, and 230.59 ms for cylinder CRC. Splash setup including rendering/table preparation took 695.68 ms in that run. Staged the matching ALFSPEED.TXT hardware build locally (SHA-256 e3b7043fbfaf1a7bf12f0ce9abeb839f1279608341edf5632e5af97c25145bf4); the USB was not mounted, so no copy or eject was performed.

## 2026-12-10 — Deploy the loading performance fix

Backed up the previously deployed Copper Dreams launcher locally and replaced only ALFSPEED/ALF.ADF on AMIGA_GOTEK with the optimized build (SHA-256 e3b7043fbfaf1a7bf12f0ce9abeb839f1279608341edf5632e5af97c25145bf4). Verified the copy byte for byte and verified the active catalog and configuration were unchanged. No game paths were modified. The first safe-eject attempt reported the volume busy; a normal retry succeeded and the USB mount disappeared. The release ZIP was not rebuilt.

Hardware comparison is pending: time from the splash appearing to the 50-game list, then Enter on the same game to its first startup screen. Check splash/scroller motion, seek speed, game boot, and Load Startup return. Emulator benchmark figures describe isolated pacing/checksum costs and are not promised end-to-end hardware times.

## 2026-12-10 — Restore proven seek pacing after a real Gotek failure

The user reported “FlashFloppy did not reply” on the performance build (e3b7043…). Treat this as a regression; successful Direct Access hardware verification of that build was never established. The exact failure stage is not yet confirmed. Catalog loading currently uses this generic message for multiple transport failures, so the text alone does not establish a missing MFM status reply.

Restored the original hardware-tested seek delay: 65 observed VHPOSR word transitions, leaving at least 64 complete scanlines between STEP pulses. Retained the prepared splash animation and table-based CRC. The withdrawn elapsed-line implementation combined VPOSR and VHPOSR with a longword read and depended on a frame-length assumption. A torn sample at rollover could credit a large elapsed delta and shorten a wait. This is a source-level failure hypothesis, not a hardware trace proving the cause. The conservative rollback removes that path without increasing firmware or catalog scope.

All 13 host tests passed. PAL A500 native smoke checks passed on both local ROMs: Kickstart 1.3 measured 1,297.22 ms for 255 animated waits, 1,117.57 ms idle and 224.96 ms cylinder CRC; 2.04 measured 1,332.80 ms, 1,137.92 ms and 228.93 ms respectively. Splash motion, menu changes, error dismissal and rereading the ordinary boot ADF passed. These remain aggregate waits without STEP pulses and a negative DA test, not positive Gotek verification. Updated the emulator documentation to make that gap explicit. Real-machine verification remains pending; no firmware change or release ZIP rebuild is needed.

Backed up the failing performance image locally under `.local/usb-config-backups/20261210-seek-recovery-091950/` and replaced only `ALFSPEED/ALF.ADF` on the UUID-verified AMIGA_GOTEK volume. The staged and reread USB image matched byte for byte: SHA-256 `1237ddb2e2e282ee0bba19fce1f2e616546a780e4c331a5df258fe0e4ed15d8b`. The active catalog, startup file and both configuration files remained byte-for-byte unchanged. No game paths were modified. The older hardware-working splash image is still backed up locally for a full rollback if needed. Safe eject of disk16 succeeded and the mount disappeared. The release ZIP hash remains unchanged. Next hardware check: cold boot to the 50-game list, launch a previously working game, then Load Startup and a keyboard reset back to A.L.F.

## 2026-12-10 — Verify the deployed catalog filename

At the user's request, independently checked the exact staged ADF against the last USB deployment hash, rather than relying on the default build metadata. `build/hardware-copper-dreams/ALF.ADF` matches the verified USB image (`1237ddb2…`) and contains both the display filename `ALFSPEED.TXT` and the actual FAT short-name lookup `ALFSPEEDTXT`; it contains no `ALFCAT` filename. The deployed launcher reads `/ALFSPEED.TXT` in the USB root. Both backed-up startup/current-image files point at `ALFSPEED/ALF.ADF`. The ordinary local `build/ALF.adf` intentionally uses the distribution default `ALFCAT.TXT`; it was not the image copied to this USB.

The catalog snapshot matches the hash verified unchanged during the last copy (`0c03e953…`). Compiled and ran the current production C parser against those exact 3,244 bytes: all 50 ALF3 records accepted, from Another World to Spindizzy Worlds. The FAT reader searches the root for all 11 filename bytes. A missing file has its own “ALFSPEED.TXT MISSING FROM USB ROOT” message; the reported FlashFloppy error is the broader transport failure path and is not evidence that the default filename was searched. The USB remains ejected, so this check establishes what was verified on the last deployment, not a new live read from the stick. No runtime code, USB files or release ZIP changed.

## 2026-12-10 — Prepare a normal full-library installation

The user rejected the collection-specific development naming and requested a normal USB using the whole library. Inventoried all 11,371 non-metadata ADF files under the connected collection's `all/` tree. Found 11,339 standard 880 KiB disks and 32 other sizes; filename titles include alternate releases. Read-only planning identified 3,148 complete numbered sets with checksum-valid first disks before checking exact content aliases. Incomplete/nonbootable titles and unsupported images are recorded individually in a private local report. No original game file is removed or renamed.

Expanded the single ALF3 runtime to 4,096 entries, 16-bit IDs/counts and a 512 KiB input bound. Replaced the full text buffer with sector-fed parsing through a 128-byte line buffer and a separately allocated record array. Cursor snapshots now copy only the visible rows; the scrollbar retains a minimum thumb and Shift+Up/Down pages through games. Added explicit sector-boundary/capacity and high-ID model tests. Both 1 MB PAL emulator profiles passed with all 4,096 records and last ID 4,095: KS1.3 selection redraw 25.79 ms, KS2.04 21.70 ms. Splash motion, ordinary boot-disk recovery and negative DA launch behavior passed; these do not verify positive USB/large-directory operation.

Added a read-only import planner and optional copy installer with exact disk-set alias detection, allocation-aware preflight, SHA-256 verification, resumable copy journals and preservation of sources. Complete disk sets are inferred only from explicit numbers and matching release/language fields. This is not a scraper and does not establish A500 compatibility. Updated the default examples/tutorial to `ALF/ALF.ADF`, root `ALFCAT.TXT`, and `folder-sort = small`, with the precise v3.44 source evidence recorded separately. Starter ZIP remains unchanged. Full catalog fingerprint validation and physical deployment are in progress.

Full validation accepted 3,145 entries and 4,617 disks after merging three complete SHA-256-identical disk-set aliases. The generated ALF3 file is 224,021 bytes, SHA-256 `f52b360d01e14cbe883c1393d24fc89fa5d35ed55df72bc2e650e79033d4b2d4`. The production parser accepted the exact file in 512-byte chunks. A full-size example exposed first disks shared across publisher releases: SHA-identical external boots are now treated as equivalent expected content, while identical copies inside a declared multidisk set remain rejected. Both runtime CRC reads remain mandatory. Cached sector CRC arrays avoid repeatedly rereading shared-cylinder alternatives. Filename-quality flags are recorded separately and are not a compatibility guarantee.

All 20 host tests passed. The exact catalog passed native 1 MB smoke checks on both real local ROMs: first/last ID, splash motion, selective repaint, dialog restoration, negative DA and a fresh ordinary boot read. Selection redraw was 33.41 ms on KS1.3 and 31.36 ms on KS2.04. A separate 4,096-entry fixture also passed on both ROMs, including allocation of the real DMA-sized Chip RAM buffer while catalog records and the splash coexist. The official default image is SHA-256 `98b0c9492fdc4c1df8e3341f48d420776b43b37475a31778e88615cd73558781`; it contains the default ALFCAT display/lookup names and no collection-specific filename. The standard emulator build also compiles. Verified USB copying is underway; no game-compatibility or positive large-directory hardware pass is claimed.

## 2026-12-10 — Deploy the full library with standard names

The first copy was stopped cleanly after 3,495 verified disks when the USB write rate deteriorated. Investigation found 5,833 newly created AppleDouble sidecars (macOS `com.apple.provenance`), consuming 191,135,744 bytes in FAT allocation units and exhausting the original space margin. Removed only those signature-checked sidecars from the new `ALF/` destination, preserving all game data and original source metadata. Replaced per-image device flushes with normal buffered copies and byte verification, followed by a final safe eject. The remaining 1,122 disks were copied and verified; the two journals were consolidated without losing any of the 4,617 unique source/destination/SHA records. The generic installer now strips only metadata belonging to newly created destinations and has a dedicated regression. All 21 host tests passed.

Installed the default launcher at `ALF/ALF.ADF` and the full catalog at USB root `ALFCAT.TXT`. Both reread copies matched their staged SHA-256 values recorded above. Verified every game's selectable disk list and the complete library folder map; reconciled all 4,617 copies with their original source paths and the 3,145 catalog records. Confirmed all 11,371 original ADF paths remain in `all/`. Updated both startup/current-image files to `ALF/ALF.ADF`; merged native/static startup, 2-second auto-selection, `folder-sort = small`, folders-first sorting and cylinder limit 255 while preserving machine/display settings. No firmware was flashed.

Backed up configuration, prior catalog, full manifest/report and verified copy journal locally under `.local/usb-config-backups/20261210-full-library-113206`. Moved the five explicitly known development directories, the old development catalog and installed firmware updater into `FFBACKUP/ALFDEV/20261210-full-library-113206` on the USB. Preserved all 67 ADF files in those archived layouts, including the old launcher and game copies. No games were deleted. No development-named launcher or catalog remains at the root. The release ZIP hash is unchanged.

Safely ejected `disk16` and verified `/Volumes/AMIGA_GOTEK` disappeared. The exact catalog passed both KS1.3 and KS2.04 1 MB emulator tests, including ID 3,144 at the bottom of the list and the active-splash DMA allocation gate. Hardware checks remain: power-on opens the full 3,145-entry library, a familiar single-disk game launches, a multidisk set exposes D01/D02/etc. in order, and Load Startup followed by Ctrl–Amiga–Amiga returns to A.L.F. Full-library load time and actual large-directory Gotek selection have not yet been measured on the machine.

## 2026-12-10 — Investigate 2:40 full-library startup and test compression

The user measured 160 seconds from the splash and proposed compression. Explained the distinction between per-sector transport CRCs and the game-image fingerprints already deferred until Play. Created an isolated source snapshot and measured representative MFM decoding, command encoding, and actual full-catalog parsing under KS1.3. Found substantial software overhead alongside the protocol captures: about 1.22 seconds to decode eight data sectors and 10.6 seconds for full text parsing/setup. A CRC lookup prototype retained checks and passed all 21 host regressions, reducing that decode benchmark to 0.86 seconds. No production transport/seek/firmware changes were made.

Measured independent 16 KiB compression blocks and tested native decrunching, CRC verification and full 3,145-record parsing. The tested tiny C DEFLATE implementation produced 89,597 bytes but needed 69.3 seconds for that CPU stage. The LZ4 prototype produced 122,182 bytes/30 minimum windows instead of 224,021 bytes/55, and completed the same stage in 19.52 seconds on KS1.3 and 20.04 seconds on KS2.04. Both tests used 1 MB, bounded scratch buffers and an active splash, with a concurrent DMA allocation gate. Saved the exact timings, source snapshots and proposed packed bytes locally. Documented primary sources, distinctions, limits and remaining integration in [the performance investigation](catalog-loading-performance.md). Runtime compressed-catalog integration and hardware end-to-end timing remain open. The USB remains ejected and the starter ZIP is unchanged.

## 2026-12-10 — Plan a measured 68000 assembly implementation

The user stated that 2:40 remains too slow, suspects unobserved problems and plans to inspect the code. Requested assembly planning. Kept the whole hardware duration unresolved rather than treating microbenchmark extrapolations as a complete explanation. Generated the current codec's actual assembly with the pinned compiler and production `-m68000 -Os` flags into ignored `build/assembly-review/alf_mfm-current.s`. Confirmed per-byte helper calls, a CRC stack temporary, and six-register save/restore on each encoding helper call. The portable decoder also repeats scans and payload extraction.

Wrote the assembly plan and ADR 0010: a non-overlapping hardware timing ledger and transaction/cache/retry counters; ABI and independent/differential tests; fused scan/decode/CRC/copy and bulk command encoding; then measured CRC-32/decrunch/parser work. Included stack/register/alignment/HUNK rules, both Kickstarts and memory configurations, interrupt-on tests, real-buffer comparisons without game writes, provisional kernel budgets and controlled hardware comparisons. Added a code-review map and roadmap entries. Direction is accepted; interfaces and numeric targets are still proposed, and no new speed result or runtime fix is claimed. This turn changes planning documentation only; the deployed ADF, firmware, USB and starter ZIP remain unchanged.

## 2026-12-10 — Implement timing counters and first 68000 MFM kernels

Implemented a constant-space exclusive PAL VBlank timing ledger, 18 counters,
128-LBA prefix trace and F10 timing/counter pages. Added FAT request-purpose
and parser scopes, DMA/timeouts, command/ACK/decode phases, both seek counts,
fresh boot/restore reads, splash/model preparation and first menu drawing.
The bucket sum reconciles exactly; OTHER retains unclassified work. Startup
begins just before splash setup; launch reporting stops after media validation
and excludes the intentional reboot delay. Kept timing independent of CIA
ownership and drive waits. Preserved proven STEP pacing and ACK freshness.

Added commented plain-68000 fused data extraction/CRC/copy and bulk command
encoding, generated immutable tables and a bounded advancing raw-capture
cursor. The sync/ID scanner stays in C. Portable C is the test oracle and is
not linked into the official runtime. The command CRC loop was refined from
word shifts to split byte tables after the first emulator measurement.

All 22 host tests passed, including exclusive nesting/rollover/trace bounds
and FAT purpose counts. Native tests exercise independent synthetic vectors,
rotational cuts, corrupt/truncated fields, later copies, null/short input, odd
payloads, canaries, random whole-command comparisons, saved registers and
stack balance. The final KS1.3 PAL A500/1 MB run passed with the exact 3,145-game
catalog and ID 3,144. Eight-sector decoding improved from 1,177.984 to 162.112 ms
with the splash active; eight-encode-average command time improved from
174.656 to 11.008 ms. The latter narrowly misses the provisional 10 ms goal.
F10 restoration, motion, ordinary boot reread and negative DA passed; selection
redraw was 33.47 ms. These are native CPU/ordinary-floppy results, not a positive
Gotek pass. Results and observation boundaries are in
[the implementation report](mfm-timing-results.md).

An earlier eight-game test passed on KS2.04. The user then requested stopping
further KS2.04 work and moving to hardware. The final KS1.3 full-catalog run
completed while the remaining sequence was cancelled; no final full-library
KS2.04 or maximum-entry rerun is claimed.

## 2026-12-10 — Independently assess the supplied code review

At the user's explicit request, a subagent assessed the pasted review against
its actual target revision, 049581c, separately from current uncommitted code.
Confirmed the FAT metadata reread and duplicate MFM extraction observations.
Corrected already-existing early return, ordinary/status separation, filter
and repaint claims. Rejected unsupported cost rankings and removal of blitter
synchronization. A dedicated 512-byte FAT cache is a candidate; its benefit
needs actual traces. Recorded root-scan/cluster-size context and other factual
corrections in [the review assessment](code-review-assessment-2026-12-10.md).
No speculative review optimization or wait removal was applied.

## 2026-12-10 — Deploy assembler/timing build for the real Amiga

Identified the mounted AMIGA_GOTEK by UUID and backed up the prior launcher,
catalog and configuration locally in
`.local/usb-config-backups/20261210-mfm-counters-151847/`. Replaced only
`ALF/ALF.ADF` with the official default-filename build, rereading it byte for
byte. SHA-256 is
`f9a0703dfc8ca3de21f2ba292466133ab5b2ab94a3332cc119d79c086c7d9974`.
Verified the exact 224,021-byte/3,145-game root catalog, FF.CFG and both startup
files remained byte-identical. Game data and firmware were not changed.
Safely ejected disk16 and confirmed the mount disappeared. The starter ZIP
retains its prior SHA-256 and was not rebuilt. Local deployment metadata is
in ignored `build/hardware-mfm-counters/deployment.json`.

Next: cold boot, measure splash-to-library, record both F10 pages before Play,
launch a familiar game, and confirm Load Startup plus keyboard reset returns.
The 160-second startup remains unresolved until the physical timing ledger
is received. Hardware success for this image is not yet claimed.

## 2026-12-10 — Record the first assembler build's real hardware timing

The user supplied photos of both F10 startup pages. Transcribed every phase
and counter, using a local magnified view for the faint numbers. Correct values
include fresh boot read 0.30 s, data capture 18.60 s and parser 10.66 s. Verified
the 18 exclusive phases sum exactly to 79.24 seconds / 3,962 nominal PAL ticks.
Stored the complete [structured hardware record](hardware-results/2026-12-10-library-startup.json)
and [interpretation](mfm-timing-results.md#first-real-amiga-catalog-result).

Read 224,021 bytes through 438 file sectors, with 10 metadata requests making
448 total. Cache hits/misses are 384/64; 64 SET_LBA commands correspond exactly
to 64 fresh data captures and 65 status captures including the initial probe.
All recorded DMA timeouts, ACK retries and decode failures are zero. Both seeks
count 255 pulses. Capture phases total 36.90 s, scan/decode/CRC/copy 20.14 s,
parsing 10.66 s, and remaining work 11.54 s. The unchanged capture length and
inspected 2-us MFM cell account for about 33.82 s of encoded transfer before
sync/scheduling; this is not a measurement of USB bulk speed.

The new result is roughly twice as fast as the earlier 160-second stopwatch
report. Kept the observation-boundary difference, missing old-code ledger,
unknown physical ROM/RAM layout and unconfirmed menu count/game launch/return
explicit. The photos do not establish those separate passes. The deployed
image/catalog hashes are attributed from the preceding verified copy; no hash
is visible on the report. Source photos and metadata remain local.

The next CPU work is the remaining bounded scanner/ID path and parser hot
loops. Compression can separately reduce capture count. Six FAT reads do not
support making metadata caching the primary explanation or next large saving.
No capture-freshness or CRC checks were weakened, and no new emulator run,
source/runtime modification, USB write, firmware update or starter ZIP rebuild
was made for this evidence-recording step.

## 2026-12-10 — Finish the assembler scanner and optimize parsing

The user requested completing the scanner/parser work and a real-Amiga test.
Implemented assembly sync search, masked ID matching and seven-byte ID CRC,
with bounded data fields and retained overlap/gap/cursor behavior. DBEQ chunks
retain a full 32-bit remainder; the native test locates a valid field past
word 65,536. C keeps protocol ownership and status/output acceptance. Existing
waits, capture freshness, command encoding and mounted-game checks remain.

Optimized ALF3 streaming to parse complete lines directly. The initial separate
field-tokenization pass measured only 10.48 to 9.16 seconds, so removed it in
favor of one-pass copy/validation helpers. Bounded field/decimal/CRC-text
assembly measured about 8.01 seconds; adding the bounded newline helper
reduced the final same-input native comparison to 10.465408 versus 7.075136 s.
Kept grammar, limits, leading zeroes, CRLF, final-line and failure behavior.
Only the parser C unit uses O2; other C stays Os.

All 23 host tests passed. The frozen-parser differential corpus includes
24,576 mutations plus chunk/capacity cases; it also passed ASan/UBSan. Native
KS1.3 checks include 256 malformed/truncated records, string canaries,
helper success/error register/stack checks and identical CRCs over every
populated record. The full catalog reached ID 3,144 on the 1 MB profile;
selection redraw was 33.344 ms, with splash motion, F10 restoration, concurrent
DMA allocation and fresh ordinary boot read after no-DA failure passing.
No KS2.04 run was made, following the user's preference. See the
[implementation report](scanner-parser-optimization.md) for exact workloads,
limits and retained artifacts.

## 2026-12-10 — Deploy the scanner/parser build

The user connected the USB while work continued. Backed up the prior
79.24-second launcher and catalog/configuration in
`.local/usb-config-backups/20261210-scanner-parser-160509/`. Replaced only
`ALF/ALF.ADF`, verified it byte for byte, and preserved the exact full catalog,
FF.CFG and both startup files. New image SHA-256 is
`42aaec8b63e2cb2561ca3312b6c2af9450eb7159c64ba3af1f78f38ab101abd6`.
Games and firmware were not changed. The starter ZIP retains its prior hash.
Safely ejected disk16 and confirmed the mount disappeared. The new physical
result is pending: capture both F10 pages before Play, compare the 79.24-second
baseline, then launch a familiar game and confirm Load Startup/reset return.

## 2026-12-10 — Record the scanner/parser hardware result

The user supplied two HEIC photos of the F10 startup reports. Read them through
local PNG previews, magnified the numeric column, and transcribed all phases
and counters into a [structured record](hardware-results/2026-12-10-scanner-parser-startup.json).
Verified all 18 phases sum exactly to 64.46 s / 3,223 PAL ticks. Counter totals,
438 sectors for 224,021 bytes, cache hits/misses, initial status plus 64 ACKs
and the two-frame per-command settle all reconcile. Every counter equals the
previous 79.24-second run, including zero DMA timeouts, ACK retries and decode
failures. Source images and EXIF data remain local.

Status decode fell 4.92 to 1.40 s, data decode 15.22 to 7.18 s, and parsing
10.66 to 7.56 s. These CPU phases explain 14.66 s of the 14.78 s total saving;
captures differ by +0.02 s and the remaining phases by -0.14 s. Recorded the
complete [before/after interpretation](scanner-parser-optimization.md#real-amiga-result-6446-seconds),
including attribution of the build/catalog to the verified preceding copy,
unknown physical ROM/RAM layout and unconfirmed menu count/game launch/return.
This is one startup result, not repeatability or broad compatibility evidence.

Capture waits are now 36.92 s, about 57.3% of total. Reducing transferred catalog
data and separately qualifying fast decrunching is the next major candidate.
Compression remains outside the official runtime. No code change, firmware
update, USB write, emulator run or starter ZIP rebuild was made while recording
these photos.

## 2026-12-10 — Implement compressed loading and the 68000 decruncher

The user requested production compression and a real-Amiga test. Selected ALZ1
independent 16 KiB LZ4 blocks with exact lengths and raw block CRC, retaining
ALF3 as the decoded record grammar. The current USB file becomes ALFCAT.BIN,
with no plaintext fallback or multiple user formats. JSON remains editable.
Recorded [ADR 0011](adr/0011-compressed-catalog.md), format, source specification,
constraints and evidence in the [compression report](compressed-catalog.md).

Wrote a deterministic package-free Python compressor, portable reference and
stream state machine, bounded 68000 decruncher/alignment-safe copies and block
CRC using the shared immutable game table. Game CRC behavior, protocol checks,
freshness and drive timing remain unchanged. Scratch buffers total 32,848 bytes
plus metadata; no whole expanded catalog or prior-block dictionary is retained.
Each block is checked before parsing, with exact total/block/end validation.
F10 ledger version 2 adds unpack/CRC phases and compressed-byte/block counters.

All 28 host tests passed, including independent liblz4 decoding, malicious and
truncated input, stream boundaries, capacity, CRC-before-parser, maximum size
and existing regressions. ASan/UBSan passed container truncations/mutations and
10,000 decoder fuzz cases. Native KS1.3/1 MB checks cover overlap offsets 1–4,
alignment combinations, canaries, CRC vectors and saved registers/stack.
The complete 3,145-record catalog matches the old parser's record CRC. Checked
scratch plus records/splash plus the real DMA-sized Chip allocation together.
UI/failure recovery and animation passed. No KS2.04 run was made.

The packed pipeline took 13.362240 s including framing/copy, decrunch, CRC and
current parsing; exclusive buckets were about 2.52/3.52/6.90 s for the three
CPU phases. Reference timing is old parsing only, not a prior compressed load.
A first C stream-copy loop measured 14.873 s overall; an alignment-safe assembly
copy removed repeated structure reload overhead. Full-library size is 126,977
bytes / 249 file sectors / 14 blocks, versus 224,021 bytes / 438 sectors before.
No physical total is yet claimed.

## 2026-12-10 — Deploy the compressed catalog and matching ADF

The user connected the USB. Backed up the current 64.46-second ADF, text catalog
and configuration locally under `.local/usb-config-backups/20261210-compressed-catalog-164641/`.
Installed root ALFCAT.BIN first, then replaced only ALF/ALF.ADF. Reread both;
host decompression matches every prior catalog byte. ADF SHA-256 is
`5ba012acc6449711b717e7be70f006275d2d8800d21577b1b79989336172964c`;
BIN SHA-256 is `31e29114dc5b0d7af2b46a26ed6610cd52be7b310d6f96c33d2f34b372904e4a`.
Archived the old root text file under FFBACKUP/ALFDEV/20261210-compressed-catalog-164641/ALFCAT.TXT
after verification. FF.CFG and both startup files remained identical; no games
or firmware were modified. The starter ZIP remains byte-identical and was not
rebuilt. Safely ejected disk16 and confirmed the mount disappeared. Rollback
restores the prior ADF and TXT together. Next: capture both F10 pages before
Play, confirm 3,145 games, 14 verified blocks, matching expanded bytes and fewer
transfers, then test a familiar game and Load Startup/reset return.

## 2026-12-10 — Analyze the compressed build's hardware result

The user supplied both new F10 pages and requested comparison with 64.46 s.
Created local PNG previews/crops without committing source photos or metadata.
Confirmed the faint status-decode row is 0.96 s and all 20 exclusive phases
sum to 49.76 s / 2,488 PAL ticks. Preserved the complete
[hardware record](hardware-results/2026-12-10-compressed-startup.json), deployment
hash attribution and one-run/unknown ROM/RAM/menu/game-test limits.

Compression saves 14.70 s / 22.8% overall. Captures save 14.90 s and MFM decode
3.30 s; decrunch plus block CRC add 6.04 s. Other phases save 1.82 s and measured
parsing saves 0.72 s without another parser implementation change. Requests
fall 448 to 256, LBA selections 64 to 38, and captures 129 to 77. All 14 blocks
are verified, recovered parser bytes remain 224,021, and transport failures
remain zero. Counts, sector rounding, two-frame ACK waits and both seeks agree.

Investigated next steps using actual source and host-only private fixtures.
Explicit 74-byte binary records packed to 103,375 bytes, or 91,531 bytes when
organized by field, using current Python compression and 16 KiB blocks. Decoded
blocks and reconstructed every record; populated-record CRC remains b07f6134.
Also measured stronger HC compression and larger blocks to bound their smaller
size gains. Current native code rejects these experimental binary payloads;
no new native speed or hardware result is claimed. Kept fixtures ignored and
committed only the sanitized [size evidence](research-results/2026-12-10-catalog-layout-size.json).

The [next-work analysis](compression-followup-analysis.md) recommends a qualified
binary payload first, then CRC hot-loop benchmarks, with larger DA windows as
a separate protocol experiment. Verified explicit sector-count support in
pinned v3.44 source and calculated the longer track/capture requirement. Kept
CRC/freshness checks and proven seek pacing. Updated compression status, ADR,
research log, performance history and roadmap while preserving earlier evidence.

This turn changes documentation only. Runtime source, ADF, firmware, USB and
starter ZIP are unchanged. No further emulator/KS2.04 run was needed for this
analysis. Documentation checks cover JSON ledger/count identities, host fixture
record equivalence and Markdown/local links; native checks belong to the next
implementation, not to this evidence-recording step.

## 2026-12-10 — Assess persistent prepared records in the boot ADF

The user asked for an opinion on caching parsed records in ALF.ADF with source
checksums. Confirmed sufficient free image space and writable-ADF support in
pinned firmware source; verified the boot payload must remain separate from
reserved cache data. Read trackdisk contracts for sector I/O, explicit dirty
buffer update, and Chip RAM transfer buffers on Kickstart 1.3. No emulator or
physical write was required to assess feasibility.

Documented the [cache proposal](adf-catalog-cache-proposal.md) as proposed, with
host-computed source IDs, short freshness checks, pointer-free/versioned records,
integrity/compatibility checks, double-copy publication, graceful save failure,
desktop pre-seeding and future performance/memory/interruption tests. Avoiding
whole-source rehashing on each boot is essential. Remaining normal-floppy reads
and the DA freshness round trip prevent claiming an instant menu. Current code,
ADF, catalog, firmware, USB and starter archive are unchanged. Implementation
and its acceptance decision remain a subsequent task.

## 2026-12-10 — Benchmark 4,096 prepared records loaded from the ADF

The user requested the maximum-size read benchmark and preferred desktop
pre-filling to remain optional for advanced users. Clarified the conceptual
pre-fill tool can patch data into an existing ADF without a compiler; ordinary
users should get automatic cache creation/refresh. Implemented an emulator-only,
read-only proof inside the existing smoke build/runner. No persistent-cache
format, source ID or writer has been integrated into the official launcher.

Explicit Python serialization places 303,104 prepared bytes plus a checked
512-byte header in reserved test sectors at byte 90,112, outside the HUNK/boot
checksum. C reads them with trackdisk, using 11 KiB Chip scratch, then checks
whole-body CRC, bounded fields/scalars and allocation guards. Body bytes are
copied into inline native records under compile-time layout assertions, with
no pointer serialization or second full record allocation. Added no assembly.

An initial stripped emulator trial exposed optimized-away launch-target stores.
Retained every actual target by comparing all mappings across translation units,
and linked the official transport. Final allocated hunks are 203,648 bytes;
maximum records land in Chip RAM and still fit with splash/UI/scratch on the
512 KiB Chip + 512 KiB slow profile. This correction was made before collecting
the reported sample set; the stripped trial is not used as the result.

Three fresh KS1.3 PAL/68000/cycle-exact/100%-floppy runs each measured 28.797120 s
from splash setup through the completed menu. Disk reads are 16.284032 s, copies
0.253760 s, plain-C body CRC 7.040448 s and bounded validation 3.902976 s. The
inclusive loader is 27.503360 s. All 4,096 entries/target mappings and guards
passed; UI reached ID 4,095, selection took 31.296 ms, and modal/favourite/F10
pixel checks passed. Effective emulator settings were inspected. Normal fake
read delay is omitted and no benchmark records are embedded in the executable.

All 31 host tests passed, including fixture bytes, all entries, image/overlap
bounds and build-mode isolation. Rebuilt official ADF byte-identically and
compiled the ordinary emulator smoke build. Native negative cases reject a
rechecksummed header count of 4,095 after one sector and a corrupted body CRC
after the full read. Restored/rehashed the benchmark ADF after those mutations.

Recorded the [report](adf-cache-benchmark.md) and
[complete structured evidence](research-results/2026-12-10-adf-cache-4096.json),
updated emulator instructions, proposal and roadmap. Timings exclude initial
ROM/executable boot, screen/font creation, external USB/DA source-ID freshness,
cache saves and refresh parsing. Identical deterministic emulator samples do
not establish physical speed/variance or successful persistent writes. This is
not a like-for-like comparison with the 3,145-game physical 49.76-second run.

Next: assess maintainable C checksum/validation and data-size improvements,
then implement versioned automatic cache refresh and test persistence/loading
on the real Gotek. Official ADF/USB/games/firmware and starter ZIP are unchanged;
no KS2.04 or AROS run was made. Private ROMs and generated artifacts stay local.

## 2026-12-10 — Optimize prepared-cache CRC and validation in C

The user requested optimizing the two C checks and rerunning the same 4,096-game
benchmark. Saved the old benchmark artifact locally, inspected the emitted 68000
code and introduced a shared portable cache-check unit linked only in the emulator
benchmark. It reuses the unchanged byte CRC table and adds 3 KiB of generated
immutable advance tables for four-byte CRC updates. All input reads remain bytes;
empty, odd-aligned and partial groups retain exact bounds. No new assembly.

Replaced indexed field loops with bounded pointer/countdown loops, byte-sized
ASCII range checks and grouped zero-padding checks; record traversal returns the
old accepted prefix. Kept all NUL/padding/scalar checks. An initial pointer/end
C trial reached 25.124032 s; countdown fields reduced validation further. Only
the CPU helper unit uses O2; transport/IRQ/wait code and catalog bytes are unchanged.

Added the generator/check, frozen old-validator and bitwise-CRC oracle. All 34
host tests passed, including 19,987 differential cases at Os/O2/ASan+UBSan, 516
exact-span allocations in each mode, independent zlib comparisons and large
CRC boundaries through 512 KiB. Each final native run verifies 1,123 cases after
the completed-menu timestamp, preserving startup timing. No host/native test
oracle or synthetic cache content enters the official build.

Three final cold KS1.3 PAL/68000/cycle-exact/1 MB/100%-floppy runs each measured
24.741696 s versus 28.797120 s: 4.055424 s / 14.1% less elapsed startup. CRC drops
7.040448 to 4.473024 s; validation 3.902976 to 2.392320 s. Combined check savings
are 4.078080 s. The inclusive loader is 23.446976 s. Reads remain 28 / 303,616
bytes and the entire header/body is byte-identical to the saved baseline. Small
I/O/UI phase changes explain the remaining timing difference.

All 4,096 records/targets and guards passed, UI reached ID 4,095 and frame-difference
checks passed; selection measured 33.344 ms. Records remain in Chip RAM, with
real targets/transport and test code retained. The array/splash/scratch still fit
on 512 KiB Chip + 512 KiB slow. Native malformed count, bad body CRC and invalid
record padding with recomputed valid CRCs all reject. Restored/rehashed the test
image afterward. Official ADF rebuilt byte-identically, ordinary emulator build
compiled, and starter ZIP/USB/firmware/games remain unchanged. No KS2.04 or AROS.

Recorded the [report](adf-cache-c-optimization.md) and
[complete evidence](research-results/2026-12-10-adf-cache-c-optimized.json), keeping
older results historical and updating the proposal, roadmap and emulator guide.
The span still excludes ROM/executable/UI initialization, source-ID DA checks and
cache writes/refresh parsing. This optimizes the read-only proof; automatic
caching and real-Gotek persistence/speed remain next implementation/validation.

## 2026-12-10 — Identifier-based automatic ADF cache

The user accepted source-ID reuse without a whole-cache CRC, prioritizing agile
68000 browsing and recovery by rebuilding. Implemented the portable C cache
controller, explicit 74-byte record codec, versioned descriptors and two reserved
banks. Added the ALZ2 source-ID header and FAT successful-prefix-stop: matches
stop after the first catalog sector, mismatches continue the same source read.
Only the current USB format is supported; JSON/ALF3 and independent LZ4 blocks
remain. Fresh imports, MFM CRC16 and mounted-game fingerprints keep their checks.

Integrated ordinary KS1.3 trackdisk reads/writes through a separate IOExtTD
request, Chip buffer, disk-change pinning, launcher identity and reserved-write
bounds. Saves invalidate/read back the inactive descriptor, write and compare
all body bytes after flush/invalidation, then commit/verify the descriptor.
Old bank and boot/program bytes remain intact. Failure leaves the validated
list usable. Normal hits retain small metadata CRCs and record bounds checks;
sane printable body corruption can pass by the accepted policy. Added F9 and
startup left-mouse force rebuild, F10 cache outcomes and safe row-tile reuse.

All 37 host tests passed, including ASan/UBSan recovery/write interruption,
read-only failure, changed IDs, forced rebuild and explicitly accepted printable
corruption. Three final KS1.3 PAL cycle-exact A500/512+512 KiB/100%-floppy runs
loaded all 4,096 records in 20.675776 s, versus the prior strict-CRC 24.741696 s.
Guest body CRC time is zero; host dumps independently matched all 303,104 bytes.
Target bindings, guards, 1,123 post-timer native checks and both F10 pages pass;
selection redraw is 31.296 ms. A native save created slot 1/generation 2, and
host inspection confirmed only its descriptor/body changed. A separate process
booted that written ADF in 20.775616 s and selected the new bank successfully.

The ordinary UI smoke verified F9 restoration. A full 3,145-game ALZ2 probe
passed record comparison, native MFM/ABI checks and expected no-DA failure.
No KS2.04 or AROS run was made. These cache timings exclude the real Gotek
source-ID query, initial ROM/program/screen/font startup and refresh/save work.
No physical cache-write or complete cached-startup claim is made.

Updated the current tutorial, architecture, requirements, source map and
[ADR 0012](adr/0012-identifier-based-adf-cache.md), preserving historical results.
The [implementation report](identifier-based-adf-cache.md) and
[structured evidence](research-results/2026-12-10-identifier-cache.json) record
layout, source/artifact hashes and limits. Built a local matched ADF/ALZ2 pair;
no USB, games or firmware were changed. Updated future package metadata only;
the existing starter ZIP remains byte-identical and is rebuilt only on release.
Next: deploy the matched pair when requested, then qualify first save, reuse,
changed catalog, F9, write protection and game launch/return on the real Gotek.

## 2026-12-10 — Saved favourites and scrolling genre categories

The user deferred hardware work and requested favourites plus more categories
than fit on screen. Implemented alphabetical filters from all distinct genre
names, 16-bit filter IDs, pinned ALL/FAVS, mouse strip panning and automatic
reveal during keyboard/joystick filter changes. Panning redraws only the tab
strip. F1 opens FAVS; F or a row-star click toggles a favourite. Removing a star
keeps the nearest remaining entry selected. Visual inspection found the compact
font lacked a left chevron; added the glyph and checked the actual screenshots.

Added exact folder/ADF-stem ON/OFF overrides independent of catalog/cache IDs.
The store has 4,116 slots across 147 two-copy pages and a two-copy directory in
unused ADF space. Flush/invalidate/readback precede directory commit; CRCs apply
only to these small preference pages. Old roots and unchanged cache/program
sectors are preserved. I/O uncertainty blocks later writes until reload. A
read-only or full store leaves stars usable in memory with FAVS NOT SAVED.

A synchronous prototype took about 4.25 s to save two pages and blocked input.
Replaced it with a priority -1 KS1.3 Exec task, private reply port/signals and
immutable snapshots. Per-page revisions retain edits made during an older
snapshot. The UI applies completion; launch/F9 drain even an in-flight writer
when a separate preference error occurs, before handing DF0 to raw DA. Added
saving/saved/error status. Worker uses no DOS/Workbench services or new assembly.

The first large-library model sorted all 4,096 games and added about ten seconds.
Changed it to deduplicate genre names with a 16 KiB hash/rank table and sort only
the 8 KiB distinct-name directory. Model/splash-end now takes 1.336256 s in the
4,096-game fixture, with a 23.520128-second cache segment and 31.744 ms normal
selection. This includes new settings/category startup overhead and excludes
real Gotek freshness lookup. Final memory and an extra 11 KiB Chip DMA allocation
pass. The previous cache-only 20.675776 s remains a historical result, not a
claim for this expanded UI.

All 38 host tests pass, including ASan/UBSan preference collisions/full capacity,
OFF overrides, interrupted/dropped writes, concurrent-edit snapshots and 4,096
unique categories. Native 300-category tests reach filter 301 and pan ordinal
298. Actual disposable ADF saves leave boot/program/catalog banks identical;
a separate process loads the saved override before input and F9 preserves the
exact resulting menu. Small-catalog background saves process 124 selection
moves, maximum 63.296 ms; 300-category direct drawing reaches 134.720 ms under
floppy contention. Save duration remains seconds while navigation continues.

The user then requested small catalogs to speed tests. Remaining UI checks used
the standard eight-game fixture (five genres, 10.240 ms normal selection); no
further large emulator runs are planned for routine UI changes. Host boundary
coverage remains. Added the [guide](favourites-and-categories.md),
[ADR 0013](adr/0013-favourites-and-scrolling-categories.md),
[structured results](research-results/2026-12-10-favourites-categories.json),
new screenshots and current tutorial/source maps. Rebuilt official/emulator
images and updated the local prepared pair. No physical USB, firmware, games,
ROM publication, KS2.04/AROS run or starter ZIP rebuild occurred. Replacing the
entire ADF resets preferences; keep its backup. Physical background-save/input,
return/reset, write protection and single/multidisk launch remain deferred.

## 2026-12-10 — Letter jumps, Space favourites and Amiga-key random choice

Implemented the user's requested quick navigation. Letters/digits select the
next matching title initial in the current category/FAVS, case-insensitively,
with wrap and repeat cycling. Space replaces F for saved favourites; repeated
Space events are ignored, freeing F for title jumps. Either Amiga key chooses
a different entry in the filtered list when possible, without launching. Enter,
keypad Enter, mouse PLAY and joystick fire retain launch behavior. New jumps
respect dialogs/F10 and chord qualifiers. Updated the footer and current guide.

The model reuses existing viewport reveal and incremental redraw; it adds no
sorting, parsing, allocation or disk I/O to letter/random selection. Randomness
uses xorshift32 mixed with input-time VBlank/beam timing and a 16-bit multiply
rather than divide. Keymapped text uses Intuition VANILLAKEY beside RAWKEY.

Direct dispatcher checks initially passed, but a guest input.device-to-Intuition
test found that KS1.3 delivered mapped letters/Space and filtered standalone
Amiga modifiers (delivery mask 3/15). Added a priority-100 pass-through observer
before Intuition, a minimal register-ABI assembly bridge and a one-writer sequence
counter. The input callback consumes nothing and does no UI/OS/allocation work;
the UI drains the sequence on VBlank. Both Amiga keys now pass the actual guest
input-chain test (all four checks, mask 0x0F), without intercepting OS reset/system events.

All 38 host tests pass, including letter/digit cycling, missing initials,
filtered random range/avoiding current selection, empty/single/modal cases and
IDs through 4,095. The eight-game KS1.3 PAL/1 MB run passes 29 keyboard assertions,
actual mapped/input-observer delivery, star save/readback and exact F9 restoration.
Actual disposable ADF changes preserve program/catalog banks. Normal selection
is 10.240 ms in this sample. Inspected the actual letter-jump/footer screenshot.
No large emulator, KS2.04 or AROS run was made. A held-preview compile check also
caught/fixed a conditional polling variable issue; the final smoke rebuild is
byte-identical to the tested image.

Recorded [ADR 0014](adr/0014-keyboard-quick-navigation.md),
[keyboard controls and tests](keyboard-navigation.md) and
[structured evidence](research-results/2026-12-10-keyboard-navigation.json).
Rebuilt official/local emulator/preview images and updated screenshots and the
local prepared ADF/catalog pair. Formats and catalog content are unchanged.
No physical USB, firmware, game, ROM publication or starter ZIP changes.
Physical keyboard/host mapping remains a later hardware check.

## 2026-12-10 — Fix cursor events on Kickstart 1.3

The user reported that cursors did not work in the interactive emulator. Read
FS-UAE settings and reproduced the failure independently of host input by adding
actual guest arrow/Shift-arrow delivery probes. All six were dropped. The
ModifyIDCMP documentation identifies mixed RAWKEY/VANILLAKEY special-key fallback
as new in V36; using it on KS1.3 was an ALF regression introduced in the previous
keyboard change, not evidence that FS-UAE misemulates the hardware.

Changed the window to RAWKEY only and opened console.device unit -1 for ROM
RawKeyConvert. Controls remain raw; text uses the current default keymap and
copied dead-key context before ReplyMsg. The Amiga observer remains pass-through.
The native eight-game test now requires all six cursor cases, raw letter/Space
conversion and both Amiga observers. All ten delivery cases, 30 keyboard
assertions, saved favourites/F9 and 38 host tests pass. Normal selection is
10.240 ms in this sample. No large emulator/KS2.04/AROS run or hardware write.

Built official/local emulator images, updated the local prepared pair and
recorded [ADR 0015](adr/0015-ks13-raw-keyboard.md), current input documentation and
[structured before/after evidence](research-results/2026-12-10-ks13-cursor-fix.json).
Enabled capture-on-click/full keyboard mode for the interactive runner, keeping
keyboard joystick emulation disabled. Stopped only the identified old ALF FS-UAE
instance and reopened the fixed eight-game build. Click captures; F12 opens the
menu/releases capture. Actual host arrow/mouse behavior awaits user confirmation.
Catalog/settings/cache formats, USB, firmware, games, local ROM privacy and the
existing starter ZIP remain unchanged.

## 2026-12-11 — Prepare the full library with readable disk names

The user requested the full catalog and physical names `D1 Full Game Name.adf`,
without added brackets. Inspected the connected normal USB: 3,145 imported games,
4,617 installed disks and 11,371 original ADFs under the separate source collection.
The existing USB still carried the older ALZ1 launcher/catalog pair. Backed up
launcher, catalog, configuration, import report and manifest locally before any
USB filename change. No game overwrite or firmware update is involved.

Verified the exact v3.44 LFN configuration and full-name comparator. Folder
launches let physical filenames change while preserving short catalog/favourite
identities. Added host-only naming validation/import defaults, a journaled
rename/resume/rollback tool and optional Python-only ADF cache prefill. The Amiga
runtime, record size and catalog formats stay unchanged. New fixtures are small;
the 4,096-record differential preparation check runs on the host, not the emulator.

All 46 host tests pass, including production C parser/cache loading comparisons,
canonical catalog stability, case/order/path rejection, interrupted rename and
rollback. Compared every actual 3,145-game prepared record with the production C
parser. Markdown fences/local links and patch formatting pass. The release starter
ZIP retains its previous SHA-256. No KS2.04/AROS or large emulator run.

Completed all 4,617 renames, with 9,234 synced intent/completion journal rows.
All current pre-rename SHA-256 values match the original verified copy journals;
post-rename size and modification time checks pass. The 3,145 folder layouts and
stable record identities match, and all 11,371 original ADFs remain in the source
collection. Full original game content was not rewritten. Reused the canonical
catalog after proving identical game hashes, metadata and record identities;
the old/new containers have identical compressed record bytes after their
respective headers. Updated the private editable manifest to the actual names.

Installed and byte-verified the prefilled ADF and matching root ALFCAT.BIN.
Configuration and firmware are unchanged; the old settings roots were empty.
The first eject command was dissented by Spotlight mds. A subsequent attempt
found no disk17, and both the volume and device were absent. The user confirmed
the stick remained physically connected. Recorded this observed removal after
the eject request separately from the failed command status; no forced unmount
or indexing setting change was used. The USB is no longer mounted/enumerated.

Extended the prefill guard test to reject a checksum-valid image whose program
would overlap reserved cache tracks; both prefill tests pass. Corrected stale
ALFSPEED references in the current boot/return guide to the normal ALF layout.
The complete 46-test host suite had already passed. No native code changed.
Hardware launch, disk swaps, saved-library startup and physical input remain
user checks. See [ADR 0016](adr/0016-readable-disk-names.md), the
[migration guide](readable-disk-names.md) and
[structured evidence](research-results/2026-12-11-readable-disk-names.json).

## 2026-12-11 — Add real genres and preserve the tested favourites

The user reported approximately 30 seconds loading and requested genre categories.
The USB returned as disk18 with the same volume UUID. Its program and prepared
catalog bytes matched the first deployment; only 80 bytes in the independent
preference region differed. Preserved that tested image and its current settings
before rebuilding. The initial eject/detach observations are historical; this
new deployment completed a successful `diskutil eject disk18`.

Downloaded bulk genre metadata from GameBase Amiga 2.0 and the WHDLoad Database.
Extracted only MDB data tables, using a pinned parser in an ignored local folder;
no downloaded executable was run. Added a Python-only CSV genre join and a
metadata-only repacker that checks source/order/identities and keeps all seven
launch fields unchanged. The new full library has 2,901 matched games across
17 genre labels and 244 unresolved entries in OTHER. Kept detailed match/source
reports locally. Source hashes and matching rules are documented.

All 49 host tests pass. All 3,145 new prepared records match the C parser, the
saved-favourite region is byte-identical to the tested input, and the installed
ADF/catalog pair was byte-verified. Configuration, firmware and game files were
unchanged. Copied the updated manifest locally and successfully ejected disk18.
No large emulator, KS2.04/AROS or starter ZIP rebuild was needed for metadata-only
changes. Physical category navigation is the next user check.

Recorded the approximate 30-second baseline with unspecified measurement bounds.
A host-only compression probe reduced the 232,730-byte prepared body to 109,102
bytes including the LZ4 container. Native decode cost and complete startup timing
remain unmeasured; the deployed cache format is unchanged. See
[ADR 0017](adr/0017-offline-genre-enrichment.md), the
[genre and performance notes](catalog-genres.md) and
[deployment evidence](research-results/2026-12-11-catalog-genres.json).

## 2026-12-13 — Exact saved-library hardware ledger: 28.96 seconds

Read the user's physical F10 photograph and transcribed all 20 phase values.
They sum exactly to 1,448 nominal 20 ms ticks, matching 28.96 seconds displayed.
The screen identifies saved-library startup. Largest buckets are ADF READ / CACHE
13.34 s, MODEL / SPLASH END 5.86 s and cached-record validation 1.92 s. Both seeks
total 2.74 s; status/data captures total 2.54 s. LZ4 and block CRC are zero.

Traced actual scope boundaries before interpreting the setup bucket. It includes
binding, favourite restore/application, category/filter initialization and splash
teardown, with nested ADF reads charged separately. The current favourite path
hashes and probes every game when overrides exist; its individual cost is still
unknown. Planned setup submeasurements before attributing or optimizing that
5.86 s. Prepared-cache compression remains the largest I/O size opportunity to
benchmark, using the existing 109,102-byte host size probe as evidence of byte
savings only. No faster boot time is claimed.

Recorded the [full hardware ledger and priorities](hardware-results/2026-12-13-saved-library-timing.md)
and [structured transcription](hardware-results/2026-12-13-saved-library-timing.json).
The last 3,145-game genre build is the assumed workload; its exact ID/count is not
visible. Transport counters and category/game/return checks were not supplied.
No runtime code, USB, firmware, ROM or release ZIP changed. Verified the integer
ledger and documentation formatting/links; no emulator or runtime tests were
needed for this evidence-only update.

## 2026-12-13 — Compare USB/ADF plain and compressed reading

Compared the recorded full-library paths using their original exclusive ledgers.
USB plain status/data captures are 36.92 s; compressed captures are 22.02 s.
With MFM decoding and command/ACK phases, their fetch subtotals are 51.02 s and
30.62 s. The new ADF read bucket is 13.34 s, including driver decode and auxiliary
ADF reads. Full startups are 64.46, 49.76 and 28.96 s respectively. The compressed
ADF's 109,102 bytes remain a host-only size probe with no timing result. Recorded
scope differences, prepared-versus-text representation, changed metadata and
single-run/workload assumptions in the [comparison](hardware-results/2026-12-13-saved-library-timing.md#usb-and-adf-plain-and-compressed-full-library-comparison).
Verified all source ledger sums and arithmetic. No runtime, USB or firmware change.

## 2026-12-13 — Implement and qualify compressed prepared ADF cache

The user requested the compressed ADF trial. Implemented the single current
ALFCACH3 layout with a metadata-checked directory of independent 16 KiB blocks,
raw-sector fallback, bounded temporary workspaces and direct native record-array
decoding. Reused the existing 68000 LZ4 decoder; added a small C encoder for
infrequent saves. Preserved source-ID freshness, no whole-body CRC on hits,
record bounds, the inactive-bank byte-verified commit and source/F9 recovery.
ALZ2 source catalogs and the independent preference format remain unchanged.

Started with eight games on KS1.3: compressed load, native save, actual ADF-file
verification and fresh-process reload pass. Then compared the same 3,145-game
catalog, code and preferences at 100% floppy speed. Raw startup was 23.375 s;
desktop-compressed startup was 19.024 s, saving 4.351 s / 18.61%. Reads decreased
13.284 to 6.647 s and decrunch added 2.229 s. The real Gotek ID/transport step is
excluded; this does not establish a new physical timing against 28.96 s.

The native C writer produced 124,416 stored bytes, committed generation 2 in the
inactive bank, and reloaded all records correctly in a fresh process. Desktop
prefill occupies 112,640 sector-aligned body bytes versus 232,960 raw. Both native
runs ended with identical free-memory counters and intact canaries. All full
loaded records and launch targets match the independent host oracle. The ordinary
eight-game keyboard/copper/favourites/F9 UI regression passes. All 53 host tests
pass, including sanitizer-backed interrupted writes, corrupt streams, allocation
fallback, mixed blocks and valid legacy-header refresh. No KS2.04 or AROS run.

Added explicit preference-only overlay support for program upgrades and prepared
the official full-catalog ADF. The user first selected local preparation, then
reported the USB connected, authorizing the copy/eject continuation. Verified its
UUID/current files, backed up the tested ADF/catalog/configuration locally,
rebuilt against its current catalog/favourites, installed and byte-verified only
ALF/ALF.ADF, then successfully ejected disk16. The catalog, configuration, games
and firmware stayed byte-identical. The starter ZIP was not rebuilt.

See [ADR 0018](adr/0018-compressed-prepared-adf-cache.md), the
[format, migration and timing guide](compressed-adf-cache.md) and
[reproducible benchmark record](research-results/2026-12-13-compressed-adf-cache.json).
Physical compressed startup, favourites, game launches and return remain the next
user checks; both F10 pages are requested before Play.

## 2026-12-13 — Physical compressed ADF result: 25.20 seconds

Read both supplied HEIC F10 photographs using local temporary viewing copies;
originals remain private. Manually transcribed 20 exclusive phases and 20 counters
with original hashes. The ledger sums exactly to 1,260 nominal 20 ms ticks.
Saved-library startup is 25.20 s versus 28.96 s raw: 3.76 s / 13.0% saved.
ADF reads decrease 13.34 to 7.40 s; decrunch adds 2.28 s. Records remain 1.90 s
and model/setup 5.88 s. Both pages show saved-library startup and the counters
show zero DMA timeouts, ACK retries and decode failures.

The 512 compressed-input bytes are the USB source prefix, not ADF cache size;
zero parser bytes/source blocks confirm the source import was bypassed. Cached
ADF decompression reuses the LZ4 timer without source byte/block counters. The
last installed 3,145-game workload is assumed, since count/ID/image revision are
not printed. Recorded source/measurement limits and comparison arithmetic in the
[hardware report](hardware-results/2026-12-13-compressed-adf-timing.md).

Next isolate binding, preference load/control, preference application, UI model
construction and splash teardown inside the remaining 5.88-second setup phase.
Favourite hashing is a candidate, not an established explanation. Hardware
interaction, launch/return and automatic C-encoder refresh/reload remain separate
checks. Validated integer ledger sums, counter relationships, arithmetic and
Markdown/local links. No runtime, ADF, USB, firmware, ROM or starter ZIP changes;
no emulator run or runtime test was needed for this evidence-only update.

## 2026-12-13 — Amiga visuals and loading feedback — ADR 0019

The user deferred more performance work and requested loading feedback and a
late-1980s/early-1990s Amiga visual pass. Kept Copper Dreams/scroller and the
full-width list. Added original chrome pixel logo shading, an eight-colour
blue-grey/amber palette, bevelled tabs/play/dialog, row edges, tiny floppy glyphs
and static copper-style trim. Kept the compact font, six rows, pinned filters,
keyboard controls and old/new-row selection redraw.

Added a stage-local game count and segmented loading bar. Cache observers report
completed prepared records and the descriptor total between completed I/O/decode
batches. USB imports show actual games found without an invented total. The final
parsed count is published before returning the source. Favourite/model stages
retain the available count. No graphics calls were added to VBlank. Real boots
have no fake count or delay; only the eight-game emulator preview demonstrates
intermediate fixture counts over its existing simulated read.

The first KS1.3 small smoke passes actual input delivery, category overflow,
partial redraw differences, dialog restoration, favourite persistence and F9.
Selection redraw is 10.24 ms with small-catalog row tiles. All 53 host tests pass,
including bounds/monotonicity of the new cache observer. The native hardware and
normal/held emulator builds compile below the reserved cache descriptor boundary.
The final native captures and [design/feedback guide](amiga-visual-refresh.md)
record the result; the original layout reference is preserved. No hardware
responsiveness or startup improvement is claimed for this visual pass. Physical
feedback/rendering checks remain open. No USB, firmware, ROM or release ZIP was
changed; detailed loading-performance work is deferred.

## 2026-12-13 — Afterglow visual trial

Kept the earlier design on `main` and tried [Afterglow](emulator-testing.md#afterglow-preview)
on `preview/afterglow`. The desktop build generates and compresses the original
sunset artwork so the 68000 can unpack it directly into three display planes.
The Copper animates the sky. The library uses a shorter banner to fit eight
titles and a sidebar with five scrolling genres plus two pinned filters.
Moving between visible games redraws the affected rows and selected details.

All 53 host tests passed. The PAL A500 KS1.3 smoke run with 12 titles and
nine genres covered splash motion, cursor keys, filter overflow, partial
redraw, simulated launch, favourite writes to a disposable ADF, F9 reload
and F10 restoration. Fixed a strip of leftover sky in F10. After the run,
adjusted the long-title spacing, launch dialog bounds and sample title,
then built and opened the interactive preview. The hardware build compiled
with a 58,064-byte payload. Real Amiga display and input checks remain open.
No USB, firmware, private ROM or release archive changed.

## 2026-12-13 — Horizontal categories in Afterglow

Moved categories directly below the sunset so Left and Right move along
the tabs while Up and Down move through the eight game rows. ALL and FAVS
stay pinned. The extra row width fits the year and disk count alongside
each title. The footer now shows the two navigation directions.

The [updated menu](screenshots/afterglow-library.png) uses measured tab
widths shared by drawing and mouse input. Arrow clicks pan the genres
without moving the game selection. Wrapping left from ALL brings the
[last genre](screenshots/afterglow-genre.png) into view by measuring at
most one screen of labels. Returning to a pinned filter resets the strip.

All 53 host tests passed, including mixed widths and 4,096 distinct genres.
PAL A500 FS-UAE tests under KS1.3 passed on both small catalogs. The eight-game
run used cached rows and measured 9.22 ms for selection redraw. The 12-game
run used direct drawing and measured 35.84 ms. Both verified scrolling,
mouse and cursor input, star persistence on a disposable disk, F9 reload,
dialog dismissal and F10 restoration. The [emulator instructions](emulator-testing.md#afterglow-preview)
describe the interactive check. The separate hardware preview compiled
to a 58,072-byte payload. Physical testing is pending. No changes were
made to the USB, firmware, ROM or starter archive.

## 2026-12-13 — Animated Afterglow library

Raised the header from 64 to 80 pixels and retained eight game rows and
horizontal categories. The footer now uses one line. Favourite save status
temporarily replaces its first two hints. F9 and F10 remain available.
Removed the Play button and its hit area. A double-click on the same game
uses Intuition's time threshold and a four-pixel tolerance. Star clicks
cannot launch a game. Enter and joystick fire keep their existing roles.

The Copper now animates five groups of stars on both screens. In the menu
it also shifts the sky gradient and water reflections. The scene and logo
are drawn once. VBlank updates colour words at 25 Hz without repainting
the library. The launcher checks the palette restore instructions, detaches
the list for F10 and switches scenes on F9. A static image is the fallback
when the Copper list cannot be installed.

All 53 host tests and both small KS1.3 PAL smoke runs passed. The first
idle test wrongly expected a selection change. Its corrected comparison
requires identical bitplanes and checks the moving colours separately.
Eight cached games measured 9.34 ms for a cursor move and 12 directly
painted games measured 36.22 ms. Both runs exercised double-clicks, stars,
F9 and F10. The no-Gotek probe recovered without selecting a disk.

The [animation](screenshots/afterglow-library.gif) uses 64 distinct Copper
palette samples and the native idle menu. All 64 GIF frames matched the
decoded pixels on readback. The [emulator guide](emulator-testing.md#afterglow-preview)
has the controls and test steps. The hardware payload compiled at 59,392
bytes. Real CRT appearance and physical input remain untested. The USB,
firmware, private ROM and release package were left alone.

## 2026-12-13 — Compact footer and ninth game row

The original shortcut line had eight blank scanlines above it and eleven
below. The first trial left four above and eight below for the CRT.
The trial used 13-pixel row spacing to fit nine titles
while keeping the 80-pixel animation and the same font. Page navigation
and mouse selection use the new geometry.

All 53 host tests passed. The KS1.3 smoke runs with eight and twelve games
verified the shortcut and save-message positions, selection redraws, animated
header, F9 and F10. The larger fixture checked the bottom pixel of the last
row and confirmed that the gap and divider ignore clicks. The refreshed
64-frame preview uses the new menu bitplanes and the recorded Copper cycle
after verifying the header pixels were identical.

The hardware and emulator previews built separately under
`build/afterglow/nine-rows/` to preserve the running emulator disk. The
hardware payload is 59,396 bytes. The next revision replaces this trial.
No USB, firmware, ROM or release package changes.

### Full-height PAL layout

Removed the overscan allowance at the user's request. The final menu keeps
nine titles at the original 14-pixel spacing. The divider sits at scanline
243 and shortcuts occupy lines 247 through 252. This centres the text with
three blank lines above and below. The same geometry applies while saving.
The [animated preview](screenshots/afterglow-library.gif) uses the final
KS1.3 framebuffer. The new hardware and interactive ADFs are in
`build/afterglow/full-height/`, separate from earlier mounted preview images.
All 53 host tests and both small KS1.3 runs passed again, including the
three-pixel padding check for the shortcut and save messages.

## 2026-12-14 — Documentation review for v1.0

- Reviewed the user paths for a starter archive and a personal collection. Updated setup, controls, catalog format, cache guidance and firmware instructions. Marked earlier prototype procedures as historical and added a [documentation index](README.md).
- Changed the starter packager to copy the maintained FlashFloppy configuration templates. Previously its generated configuration differed from the tutorial on folder sorting and the Direct Access cylinder setting.
- All 53 host tests passed. In a temporary USB layout, generated ALFCAT.BIN from the tutorial's two-game JSON example and decoded it to confirm both titles. The second disk was a synthetic fixture. This checks catalog generation only.
- Added a [release checklist](release-checklist.md) for the final candidate, including hardware acceptance, the archive identifier and redistribution evidence. Left the existing ZIP, USB and hardware untouched.

## 2026-12-14 — Emulator walkthrough video

Captured the eight-game UI fixture in FS-UAE on Kickstart 1.3. Edited native splash and menu checkpoints with the captured Copper animation into two captioned H.264 exports at 960 × 720 and 50 fps. The 30-second cut ends with the Space shortcut. The 72-second walkthrough includes Favourites, the simulated launch dialog, USB layout and the two return procedures. Used Lotus Turbo II to keep the selection consistent across the emulator shots. Both exports decoded through the final frame. Local outputs are under `build/video/afterglow-introduction/`.

### Commodore 1084 walkthrough edit

Reframed the 72-second emulator walkthrough at 1600 × 900. A 1084-style bezel surrounds the 4:3 launcher picture. Faint scanlines and edge shading apply inside the glass. Tutorial captions sit to the right, and USB and reset instructions appear on separate reference cards. Inspected sample frames and decoded all 3,600 frames of the final H.264 export at 50 fps. The edit is available locally as `build/video/afterglow-introduction/ALF-walkthrough-1084.mp4`.

Strengthened the walkthrough CRT effect with curved scanlines, an RGB phosphor mask, highlight glow and darker glass edges. Verified the full 72-second export decodes at 50 fps and checked the lettering and favourite star in a scaled frame. Local video: `build/video/afterglow-introduction/ALF-walkthrough-1084-CRT.mp4`.

Reduced the CRT curvature coefficients by about 75% for the 72-second walkthrough. Kept the approved phosphor texture, scanline strength and glow settings. Verified all 3,600 frames of `ALF-walkthrough-1084-gentle-curve.mp4` decoded.

Added 0.4-second eased picture dissolves between walkthrough shots. Each changing caption fades out and back in separately. Verified the full 72-second video decoded at 50 fps. Local export: `build/video/afterglow-introduction/ALF-walkthrough-1084-fades.mp4`.

Created Last Light on Paula, a four-channel ProTracker MOD for the sunset walkthrough. The local composition script creates the score and all eleven PCM instruments from oscillators and seeded noise. VLC decoded the 72-second module. Mixed that render under the walkthrough, copied the video stream, and verified the final stereo export decoded through frame 3,600. Video, module and generator are in `build/video/afterglow-introduction/sunset/`.

## Public starter preview 2

Rebuilt the hardware ADF from main and matched the full-height PAL build hash. All 53 host tests passed. The starter includes Solid Gold, its source and notices, the ALZ2 catalog and the optional STM32F105 update. Trap Runner was excluded pending permission for the complete disk image. The README links directly to the GitHub release asset.
