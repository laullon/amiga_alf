# ADR 0005 — Native ROM-library UI on a self-booting raw ADF

Date: 2026-12-08. Status: accepted for the first UI prototype.

Use C for the UI and portable state model, with a small assembly entry and public-domain HUNK bootloader. Use classic ROM Intuition/graphics calls rather than implementing a custom input/display takeover immediately. These services do not require Workbench. Compile locally with a pinned macOS arm64 AmigaPorts toolchain and pack the raw ADF using a validated Python builder. Keep third-party tools out of Git.

Consequences: native UI development becomes runnable now. ROM routines and single-buffer redraw need performance/compatibility measurement on KS1.3. The compiled sample model is a provisional library implementation; production indexing, artwork and persistence remain future work. A separate emulator-only probe image enables actual framebuffer capture without macOS desktop permissions; the normal image excludes those calls. AROS testing is explicitly separate from minimum-machine qualification.
