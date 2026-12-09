# ADR 0006 — Full-width library and separate Gotek diagnostic

Accepted on 2026-12-09. Updates the presentation choice in ADR 0005 and follows the stock firmware path in ADR 0001.

The user declined the screenshot preview after seeing it in the emulator. Remove the preview pane and asset pipeline, including the earlier procedural fallback. Use the width for the game list and its genre, year and disk count columns. The eight menu colours fit in three bitplanes. Keep cached row rendering, and measure selection changes against the last cached preview layout. Future metadata collection can be considered separately.

First establish an observable response from the real Gotek before wiring drive access into the launcher. Build a separate, read-only bootable ADF with an explicit confirmation, a bounded raw MFM read and its own results screen. Leave the normal launcher independent of hardware communication. Requiring a DF0 boot and a track-zero start gives the test a known drive and position to restore. The next test gate is a valid status sector on the physical Gotek with the installed firmware. Game selection, multidisk handling and reboot remain later verification gates.
