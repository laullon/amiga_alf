# ADR 0004 — Native emulator UI with a simulated library

Date: 2026-12-08. Status: accepted for UI development.

Use the already installed FS-UAE to test the actual native launcher UI in a bootable ADF with no Workbench/HDD. Isolate library/session operations behind an interface so the emulator build can use a deterministic sample catalog while the real build uses FlashFloppy. Start with 512 KB chip + 512 KB slow RAM as a provisional 1 MB A500 configuration; confirm actual hardware layout later.

Consequences: graphical/input work can progress independently of Gotek transport and reset detection. UI simulation must visibly identify simulated launches and never count as hardware-integration evidence. A native toolchain, boot image and user-supplied KS1.3 ROM are still needed before the first run. See emulator-testing.md for scope and sources.
