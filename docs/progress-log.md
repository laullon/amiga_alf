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

Next: native build/toolchain feasibility, authoritative boot-priority evidence, slot/mount completion trace, and reset-observability experiment plan. Phase zero is underway, not complete.
9. Initialized local Git repository on `main` after workspace metadata permissions required an approved retry. Files are uncommitted for review. Both upstream clones remain clean. Final test rerun: all 5 passed; Python compilation passed. CLI smoke checks: empty inventory works; invalid slot returns exit code 2 with a clear error. No native build or hardware test claimed.

## 2026-12-08 — Relocation and GitHub publication

User requested moving the project to `/Users/laullon/dev/amiga_alf` and pushing it to GitHub. Selected `laullon/amiga_alf`, private by default because visibility was unspecified. Move the entire workspace, including ignored upstream reference clones; those clones remain excluded from GitHub. Initial project files will be committed and pushed on `main`. Publication result is recorded after verification.

Relocation succeeded. All five tests passed again at the new location. Created private repository https://github.com/laullon/amiga_alf and pushed initial commit `cc94188` to `main`; origin tracking configured. Upstream reference clones were not included.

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
