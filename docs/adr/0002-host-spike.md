# ADR 0002 — Host-only phase-zero spike

Date: 2026-12-08. Status: accepted for phase zero.

Use dependency-free Python for inventory and DA command-byte experiments. Rust remains a candidate for the production manager; this does not choose the native launcher language. Do not bundle third-party binaries or game data. Avoid guessed multidisk grouping: report individual images until explicit metadata or a reviewed grouping rule exists.

Consequence: useful tests can run now without MCU identification, ROMs or a cross-compiler. Host tests establish byte layouts and scanning behavior only, never hardware interoperability.
