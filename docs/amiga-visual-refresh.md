# Amiga visual refresh and loading feedback — 2026-12-13

> Development history. For the current setup, controls and return procedure, use the [first-tester guide](first-test-guide.md).

The user paused further loading optimization and requested clearer feedback plus
a late-1980s/early-1990s Amiga appearance. This pass keeps Copper Dreams and the
full-width library, adding chrome pixel lettering, amber selection, shallow
bevelled gadgets, blue-grey panels, floppy glyphs and a restrained copper-style
rule. All graphics are original native primitives; no images or downloaded art
are loaded by the launcher.

![Native refreshed library](screenshots/alf-game-deck.png)

## Loading

![Native loading feedback](screenshots/alf-loading-feedback.png)

The splash shows the current operation, a game count and a segmented bar:

- During the USB identifier search, the stage and moving scroller show activity.
- Fresh USB import shows `N GAMES FOUND`; the record total is unknown until parsing
  finishes. No percentage or remaining-time estimate is invented.
- A prepared ADF cache supplies its descriptor's actual game total. The count
  advances after completed reads/decompressed blocks; the bar measures that
  stage's record progress. A block split through a record counts only complete
  records.
- Completing a source import publishes its final parsed count. Favourite restore
  and model preparation keep the available count visible while naming that stage.
- Saving has its own stage text. The counter/bar describes available records,
  not a promise that all disk writes or subsequent setup have finished.

The optional cache observer runs in task context between completed device
requests. Raw native reads keep the same existing 22-sector transfer batches;
compressed callbacks run after a bounded block decode. Repeated counts do not
redraw the strip. Nothing calls graphics or starts blitter DMA from VBlank, and
feedback uses no CIA timer or extra drive requests.

The feedback strip lies outside the Copper bands and scroller. The existing
three-bitplane 320x256 display and compact font remain. Large libraries still
paint rows directly; small fixtures can use pre-rendered row tiles. Selection
continues to repaint only its old/new rows. ALL/FAVS stay pinned, with scrolling
alphabetical genre tabs. The existing keyboard/mouse/joystick controls, favourites,
source identifier, cache format and launch/reset policy are unchanged.

## Local preview and checks

```sh
python3 tools/build_ui.py --emulator --splash-preview
python3 tools/run_ui.py --splash-preview
```

Press Enter, Space or click to leave the held preview. The ordinary emulator
fixture has eight sample games, a six-second visual loading demonstration and
simulated launches. Its demonstration counts are fixture-only. The official
hardware path has no timed hold or artificial game-count sequence: its observers
report actual parsing/decompression. The compact fixture keeps iteration quick.

The small KS1.3 native smoke checks Copper/scroller activity, keyboard delivery,
category overflow, favourite persistence on a disposable image, F9 reload,
dialog restoration and bounded selection/favourite pixel changes. Selection
redraw measured 10.24 ms in the initial eight-game check; this is emulator timing
with row tiles, not a full-library hardware responsiveness claim.
All 53 host tests passed, including a monotonic/bounded callback check in the
existing compressed-cache controller test. The official ADF and normal/held
emulator builds compile within the reserved cache boundary. No KS2.04/AROS run,
USB transfer, firmware update or starter ZIP rebuild was made for this pass.
Physical loading-feedback/rendering qualification remains open. See the
[machine-readable verification record](research-results/2026-12-13-ui-visual-refresh.json).

The original design reference stays at [alf-library.png](screenshots/alf-library.png).
[ADR 0019](adr/0019-amiga-visual-feedback.md) records the display/observer decisions.
Further performance tuning, including a split of the broad model/setup bucket,
is deferred at the user's request.
