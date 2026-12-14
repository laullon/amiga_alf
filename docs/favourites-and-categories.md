# Favourites and scrolling categories — 2026-12-10

Status: implemented; final emulator evidence is recorded below. Real Gotek
qualification is deferred because the user cannot test hardware now.
[ADR 0013](adr/0013-favourites-and-scrolling-categories.md) records the decisions.

## Controls and behavior

- **Space** toggles the selected game's star. Clicking the rightmost star column
  selects and toggles that row. The visual change is immediate.
- **A–Z / 0–9** jumps to the next matching title initial in the current list; repeats cycle and wrap. Either **Amiga** key selects another random game without launching. See the [keyboard controls](keyboard-navigation.md).
- **F1** switches between ALL and FAVS. Both tabs remain visible while genres scroll.
- **Left/right**, including the joystick, cycles through all filters and reveals
  the active genre. The list preserves the selected game when it belongs there.
- Click **< / >** to pan the genre strip without changing the active filter or
  game selection; click a visible genre to filter its games.
- **Up/down** moves through games; **Shift+Up/Down** pages as before.
- Removing a star in FAVS selects the next game at that position, or the previous
  one at the end. Removing the last favourite shows the empty-state message.

Every distinct `genre` in the catalog becomes an alphabetical category. The
current catalog grammar allows 1–9 uppercase letters/spaces and one genre per
game. No category list is compiled into the launcher. There can be as many as
4,096 distinct genres, plus ALL/FAVS; categories above 255 remain reachable.
Missing authoring metadata still gets the generator's UNKNOWN default. This
change does not introduce multiple tags per game or a different catalog format.

## Persistence and feedback

The manifest's `favourite` value is the initial default. User choices are
separate ON/OFF overrides, keyed by the exact short folder and boot-ADF stem.
They survive reset, catalog regeneration, changed titles/genre/order and F9,
provided those game paths and the same writable ALF ADF remain. Different paths
are different identities. Renaming a folder/boot filename will not inherit its
old preference; identical path aliases share it. No fingerprints or game files
are changed by a star edit.

After one second without input, ALF saves changed pages in a low-priority task.
The left side of the footer shows SAVING FAVOURITES... during a write. Wait
for FAVOURITES SAVED before powering off or changing Gotek images. The message
lasts three seconds on PAL, then the shortcuts return. FAVS NOT SAVED stays
visible on failure.
Game launch and F9 finish pending saves before taking ownership of DF0 for
Direct Access. Write errors remain nonfatal; the in-memory choices still work.
After an I/O failure, further writes stop until restart/reload to avoid reusing
an uncertain commit. Restore a writable launcher and restart to retry.

These preferences live in the ADF. Back it up: replacing the whole file with a
fresh launcher also replaces the saved choices. The catalog cache and favourite
settings are independent, so rebuilding the cache does not reset them. There
is no export/merge UI yet. The bounded store holds 4,116 path overrides, including
old paths retained after library edits; a full store reports unsaved choices.

## Keeping browsing responsive

The initial synchronous prototype saved two dirty pages in about 4.25 seconds,
which stopped input during the operation. That did not meet the responsiveness
goal. The shipping implementation uses an Exec task at priority -1, with its
own 8 KiB stack, message port, signals and trackdisk request. It uses no DOS or
Workbench services. See the [AddTask contract](https://d0.se/autodocs/exec.library/AddTask).

Only the UI task changes the preference table or publishes completed settings.
The worker receives an immutable 1 KiB page/directory snapshot. A per-page
revision preserves edits made during an older snapshot's write. At most one
snapshot is outstanding. Before launch/F9 the UI waits for completion; ordinary
browsing never waits for the save job. Trackdisk's own scheduling/interrupts can
still affect frame times; this is not a hard real-time latency guarantee.

Dynamic category preparation uses an 8 KiB index and a 16 KiB hash/rank table.
It deduplicates genre names before sorting only the distinct categories. A
first full-game heap sort added about ten seconds to the 4,096-game test and
was replaced. The hash table is reused for rank mapping; no third array is needed. Runtime cursor movement inspects only
visible rows. Panning the category tabs redraws only the 19-pixel strip. Choosing a
category rebuilds the filtered list. The tabs use the same measured positions
for drawing and mouse clicks. Returning to ALL or FAVS reveals the first
genres again.

## ADF settings layout

The existing program boundary, cache descriptor offsets and two record banks are
unchanged. Settings occupy previously unused sectors between them. The generic
trackdisk writer additionally permits only the following exact sectors.

| Region | Byte offset | Bytes |
| --- | ---: | ---: |
| Settings bank 0 | 78,848 | 75,264 (147 × 512) |
| Settings bank 1 | 154,112 | 75,264 (147 × 512) |
| Directory root 0 | 236,544 | 512 |
| Directory root 1 | 242,176 | 512 |
| Catalog bank 0, unchanged | 270,336 | 303,104 maximum |

Each settings page has `ALFPAGE1` at 0, big-endian page index at 8, reserved zero
at 12, 28 records at 16, reserved zero at 492, and CRC32 of bytes 0–507 at 508.
Each 17-byte record stores eight zero-padded folder bytes, eight ADF-stem bytes,
and state 0=empty, 1=OFF, 2=ON, 3=tombstone. The ADF extension is always `.ADF`.
The CRC hash selects an open-addressing slot; all 16 key bytes are compared,
so hash collisions never merge distinct identities.

Each root has `ALFPREF1` at 0, version 1 at 8, nonzero generation at 12, a
19-byte used-page bitmap at 16, a 19-byte page-copy bitmap at 35, zeros at 54,
and CRC32 at 508. Only referenced pages are read. Reading bank 0 then bank 1
avoids repeatedly seeking between banks. A missing root means catalog defaults;
a corrupt referenced page blocks writes while retaining readable overrides.
Tombstones prevent a damaged page from truncating another key's probe chain.

A save writes the inactive copy of one page, flushes/invalidates and compares
its readback. It then writes the inactive root, flushes/invalidates and compares
that too. The prior root/page remains available until commit. Any failure,
including uncertain final readback, blocks subsequent writes until reload.
These are small settings checks, not a reintroduced whole-catalog/cache CRC.
No raw USB FAT writes or FlashFloppy firmware changes are introduced. Emulator
interruption tests do not establish physical USB power-loss durability.

## Validation and reproduction

The host suite covers 4,096 unique categories, 16-bit filter IDs, alphabetical
sorting, repeated tab panning without changing games, empty lists, page movement,
favourite removal and 20,000 randomized actions. ASan/UBSan preferences tests
cover 4,116 overrides, collisions, explicit OFF values, interrupted and dropped
page/root writes, write protection, invalid keys, corrupted pages and an edit
arriving while an earlier snapshot is saved.

Native UI checks capture actual bitplanes for category panning, a far category,
the pinned FAVS view, saved state and F9. A separate process checks persisted
preferences before any scripted edits. The host checks that actual ADF changes
are confined to settings regions, preserving boot, code and catalog banks.
The 300-category fixture exercises IDs above 255; the 4,096-game cache mode
checks large-library memory/UI coexistence. No KS2.04 or AROS run is needed.

```sh
python3 -m unittest discover -s tests -v
python3 tools/build_ui.py --emulator --smoke
python3 tools/smoke_ui.py --favourites-write-test --output build/favourites-write-ks13
python3 tools/smoke_ui.py --image build/favourites-write-ks13/writable-favourites.adf --expect-saved-favourites --output build/favourites-cold-ks13
python3 tools/build_ui.py --emulator
python3 tools/run_ui.py
```

The write test uses a disposable copy with FS-UAE direct image writes enabled.
Ordinary local UI runs use FS-UAE's overlay behavior; emulator preferences are
not the physical USB's preferences. Keep local ROMs private. The starter ZIP
is rebuilt only for a release and was not updated for this feature.

## Recorded KS1.3 results

All **38 host tests pass**. The [structured evidence](research-results/2026-12-10-favourites-categories.json)
contains exact sources/builds, reports and artifact hashes. The ordinary eight-game
fixture has five genres and overflows the strip; it is the default for routine
emulator checks. Larger count cases remain fast host checks unless a specific
change justifies native measurement. This follows the user's request to speed
up testing with a small catalog.

| Native case | Result |
| --- | --- |
| Eight-game / five-genre UI | 10.240 ms normal selection; 124 moves during one background page save; maximum 63.296 ms |
| 300 distinct genres | Filter 301 visible/reachable; pan ordinal 298; 66 moves during save; maximum 132.672 ms |
| Fresh process from written 300-game ADF | Loaded generation 2 and second-game override before input; F9 retained exact menu; maximum concurrent redraw 134.720 ms |
| 4,096-game cache and UI | All records, targets, guards and 1,123 helper cases pass; normal selection 31.744 ms |
| Final large-library memory | 165,280 free Chip bytes / 328,392 free public bytes; additional 11 KiB Chip DMA allocation passes |

The 300-game direct-painted list costs more per move than the eight-game tile
cache. KS1.3 floppy task work also affects scheduling/memory bandwidth. The
160 ms concurrent-move guard covers that tested contention case; it is not the
normal cursor target or a hardware latency guarantee. Saving two changed pages
still takes about 5.3–5.7 seconds in these animated tests, but the UI task keeps
processing input. A reset during that pending interval can lose new edits.

After replacing the rejected full-game genre sort, the 4,096-game cache segment
plus new settings/category preparation reaches the completed menu in **23.520128
seconds**, including 1.336256 seconds in model/splash end. This is 2.844352 seconds
more than the earlier 20.675776-second cache-only UI revision, principally the
new settings lookup/initialization and category preparation. No full cache-body
CRC has returned. This single emulator sample has an empty saved-settings store
and excludes the actual Gotek identifier query; populated-settings startup and
physical timing remain unmeasured. The discarded all-game sorting prototype
was 32.126720 seconds and is not the shipped algorithm.

![Saved favourites in the native UI](screenshots/alf-saved-favourites.png)

![The category strip after panning, with the list unchanged](screenshots/alf-categories-scroll.png)

## Physical work deferred

When hardware becomes available, check background saves with keyboard/joystick
navigation, persistence through return/reset, write-protected ALF behavior and
a single/multidisk launch after changing stars. Confirm enough Chip RAM for
simultaneous disk DMA, screen and splash on the target memory layout. Test a
catalog edit/rebuild retaining the same game paths. No physical USB, game or
firmware write was performed for this work.
