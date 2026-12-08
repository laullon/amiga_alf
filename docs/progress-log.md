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
