# ADR 0019: Amiga visual refresh with truthful loading feedback

Date: 2026-12-13

Status: accepted; implemented and checked with a small KS1.3 native fixture.
Physical visual/feedback qualification remains pending.

## Context

The user requested a late-1980s/early-1990s Amiga feel and loading feedback such
as a game counter, while deferring further performance optimization. The target
remains a 68000 A500 with 1 MB, Kickstart 1.3, a PAL display and no Workbench/HDD.

## Decision

Keep Copper Dreams/scroller, the compact full-width list, pinned ALL/FAVS,
scrolling genre tabs and existing input behavior. Use eight colours, original
chrome pixel lettering, blue-grey bevelled panels and amber selection. Do not
add artwork, extra bitplanes or a continuously redrawn menu.

Use optional task-context observers for actual decoded/parsed counts. Prepared
cache descriptors provide a known total; fresh source imports show games found
until the total is known. The bar measures the record-reading stage, while stage
text explains favourite restore, model preparation and saving. Do not invent a
whole-boot percentage or estimated time. The emulator's existing timed fixture
is explicitly a demonstration; official boots use real work only.

Keep observers outside pending disk requests and interrupt graphics. Retain the
same raw transfer batches and compressed-block bounds. Skip repeated feedback
values. Preserve cache/source/preference layouts and partial row redraw.

## Consequences

Users can see loading activity and game progress. The extra drawing has a small
cost that remains to be measured on the physical Amiga. Native emulator checks
and host callback bounds establish behavior without claiming a new hardware
startup time. Further performance work is deferred. See the
[visual guide and evidence](../amiga-visual-refresh.md).
