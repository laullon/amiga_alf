# 0008 — One runtime launcher and a shared emulator UI

Date 2026-12-10. Status accepted. Supersedes the build-mode proliferation recorded in ADRs 0004–0006; their research and hardware evidence remain historical records.

Keep one official `ALF.adf` with the original library layout. Remove standalone hardware status, named-image, boot-marker, embedded-game and timing-display editions, plus the old HxC/host protocol experiments. Move the actual FlashFloppy transport into `amiga/flashfloppy`.

Retain `--emulator` for the same parser/model/renderer with explicit local fixtures, `--smoke` for scripted bitplane checks and `--probe` for the real no-DA failure path. Keep small host regressions for the retained production components. No emulator fixture, debugger trap or simulated launch enters the official build.

Use one ALF3 format with genre/year/initial-favourite fields. Pre-release format compatibility is not required. Keep favourites in memory; persistence needs a separate reviewed USB write design. Use per-game bytes instead of a 32-bit favourite bitmap for the 64-game limit. Remove top-of-screen transport timing so runtime and emulator use the reference layout.
