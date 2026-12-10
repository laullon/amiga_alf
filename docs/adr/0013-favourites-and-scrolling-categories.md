# ADR 0013 — Saved favourites and scrolling genre categories

Status: implemented; host and KS1.3 emulator checks pass; physical qualification pending. Date: 2026-12-10.

The F favourite binding below is superseded by [ADR 0014](0014-keyboard-quick-navigation.md): Space marks favourites and letters navigate. The settings architecture is unchanged.

## Context

The user cannot test hardware now and requested working favourites and more
categories than fit on the screen. Fixed ACTION/RACING tabs omit other genres;
session-only favourites are lost on reset. An A500 must remain usable while
saving a preference, rather than pause for disk I/O during navigation.

## Decision

Derive one category per distinct catalog genre, sorted alphabetically. Keep
ALL and FAVS pinned, with variable-width genre tabs in a horizontally scrolling
strip. Mouse arrows pan the strip without changing the game list. Keyboard or
joystick left/right changes filters and reveals the selected category. Use
16-bit filter IDs through the 4,096-game bound, not a byte-sized category limit.
The existing ALZ2/ALF3 and prepared-cache layout stay compatible; the UI builds
its own category directory from genre strings.

F toggles a favourite; clicking the star column toggles that row; F1 switches
between ALL and FAVS. Removing a favourite selects its nearest remaining
neighbor. Save explicit ON and OFF overrides by exact short folder/ADF-stem
identity, independent of title, order, genre, catalog ID and prepared-cache bank.
Catalog favourite values are defaults only when no user override exists.

Use two copies of small settings pages and a two-copy directory in previously
unused ADF space. Update one page and commit its verified directory last.
After an idle second, a low-priority KS1.3 Exec task performs ordinary trackdisk
writes with its own reply port. It receives one immutable snapshot; the UI
applies completion and keeps any newer edits dirty. The UI continues processing
input. Drain pending work before game selection or F9, while ALF is mounted.

## Consequences

Physical write timing remains a hardware gate. The first synchronous prototype
passed persistence but paused for about four seconds when saving two pages;
it was replaced before completion by the background task. UI status distinguishes
saving, saved and failed. Resetting while saving can lose pending edits.
Read-only/unavailable storage permits session use and shows FAVS NOT SAVED.

Settings consume at most about 75 KiB of public memory plus an 8 KiB worker
stack, and reserved disk sectors that do not overlap program/cache banks.
Only used pages are read on boot, in physical bank order. No whole-catalog
rewrite or full-cache CRC is added to favourite edits. Identity changes and
replacing the entire ADF reset the corresponding preferences; retaining the
old ADF is the backup. The [implementation report](../favourites-and-categories.md)
records byte allocation, tests, timings and remaining limits.
