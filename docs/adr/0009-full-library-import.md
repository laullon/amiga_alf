# ADR 0009 — Full libraries without a test-specific USB layout

Status: accepted, 2026-12-10.

## Context

The user requested a normal installation and their whole collection instead of the 50-game development layout. The connected `all` library contains 11,371 ADF files, including alternate releases and nonstandard sizes. A 64-entry model and full 8 KiB text buffer cannot represent this collection. The A500 target still has 1 MB RAM. Original game files must be preserved.

## Decision

Use `ALF/ALF.ADF` beside per-game short-name folders and root `ALFCAT.TXT`. Keep ALF3 as the sole format. Stream text from the FAT reader through a bounded line parser into a separately allocated record array. Limit the runtime to 4,096 records and 512 KiB of input; use 16-bit IDs/counts and keep cursor repaint work limited to visible rows.

Provide a desktop importer with read-only planning, explicit numbered disk grouping, private source/alternative/exclusion reports, host validation aliases and optional verified copies. Preserve the original collection. Keep inferred metadata and compatibility claims distinct. Check filesystem allocation costs before copying and retain a resumable journal.

Use FlashFloppy `folder-sort = small`. Inspected v3.44 source falls back to full unsorted enumeration when sorting cannot fit, whereas `always` completes with the entries already collected. Small per-game folders remain sorted, with disk one first. No additional firmware patch is needed.

## Consequences

A complete collection takes longer to read than 50 records and uses several hundred KiB of record/model storage. Host validation and a 1 MB emulator check are required before copying the launcher. Positive USB reading, very large native folder selection, game compatibility and multidisk continuation remain real-machine checks. Starter ZIPs remain release-only artifacts.
