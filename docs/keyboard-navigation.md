# Keyboard game navigation — 2026-12-10

Status: implemented and checked on host and the small KS1.3 emulator fixture.
[ADR 0014](adr/0014-keyboard-quick-navigation.md) records the decision.

| Key | Action |
| --- | --- |
| A–Z / 0–9 | Select the next title starting with that character in the current list |
| Repeated letter | Cycle matching titles, wrapping to the start |
| Space | Toggle the selected game's saved favourite |
| Left or right Amiga | Select another random game in the current list |
| Enter / keypad Enter | Launch; Enter also dismisses a launch dialog |
| Up/down / Shift+Up/down | Move one game / one page |
| Left/right | Change category |
| F1 | Switch between ALL and FAVS |
| F9 / F10 | Rebuild catalog cache / show timing report |

Letter matching is case insensitive, uses the first title character, and retains
the catalog's current ordering. Search starts after the cursor and wraps once.
With no match, the cursor stays put. F is now an ordinary letter jump. Space
updates the star immediately and uses the existing background preference save.
Holding Space does not repeatedly toggle it; wait for FAVOURITES SAVED before
power-off as before.

Random selection preserves the active category or FAVS and never launches.
It chooses a different entry whenever at least two exist. Empty lists and a
single entry need no movement. Both jumps reveal the selected row through the
existing viewport logic. They do no disk reads, catalog parsing or allocation.
Dialogs and F10 ignore letter/random jumps. Enter/Escape remain their controls.
Ctrl/Alt/other-Amiga qualifiers prevent shortcut chords from being treated as
ordinary navigation; the OS retains its reset/system-key handling.

## Input and target implementation

The window requests **IDCMP_RAWKEY only**. Mixing RAWKEY and VANILLAKEY with
raw special-key fallback was added in V36 and dropped cursor/function events
on KS1.3. The user caught that compatibility regression. See
[ADR 0015](adr/0015-ks13-raw-keyboard.md) and the
[ModifyIDCMP contract](https://d0.se/autodocs/intuition.library/ModifyIDCMP).

Printable raw keys use the ROM's
[RawKeyConvert](https://d0.se/autodocs/console.device/RawKeyConvert) in console.device,
opened at unit -1 for conversion only. A null KeyMap uses the active default
map; single-byte output feeds the letter jump. This needs no Workbench or newer
keymap.library. Dead-key context is copied before ReplyMsg. Arrows, function
keys, Space, Enter and Escape retain their raw control handling.
Raw codes 0x66 and 0x67 identify the two Amiga keys; see the classic
[keyboard layout table](https://amigadev.elowar.com/read/ADCD_2.1/Libraries_Manual_guide/node0479.html).
Only key-down events act; repeat events for Space/Amiga are suppressed.

`amiga/ui/model.c` searches bounded filtered IDs and chooses random positions.
The random path uses xorshift32 and a 16-bit multiply to avoid a divide; the UI
mixes VBlank/beam timing at keypress. The current game is excluded from selection.
`amiga/ui/main.c` dispatches raw controls and ROM-converted text after copying message data,
and routes Space through the existing persistence-aware favourite action.
No message address is retained after ReplyMsg.

The first real input-chain test exposed a KS1.3 detail that direct dispatcher
calls missed: letters/Space reached the window, but standalone Amiga modifier
presses did not. `ui/keyboard.c` now registers a priority-100 input observer before
Intuition. It counts eligible, non-repeated Amiga key-downs and returns
the entire event chain unchanged. It performs no graphics, allocation or OS
calls in input context. The UI drains its sequence counter on VBlank and changes
the selection there. A small documented assembly bridge adapts the input-handler
register ABI to C; keyboard policy and randomness stay in C. See the
[IND_ADDHANDLER contract](https://d0.se/autodocs/input.device/IND_ADDHANDLER).
No filesystem work is added to letter/random navigation.

## Checks

All 38 host tests pass. Model coverage includes case folding, repeat cycling,
wrap, digits, no match, F as a letter, category/FAVS restrictions, random range
and avoiding the current game, dialogs, empty/single-entry lists and IDs through
4,095. Existing preference recovery and category tests still pass.

The eight-game KS1.3 PAL A500/1 MB emulator run adds **30 native keyboard
assertions** through the same dispatch adapter as live input. It checks mapped
text, Space/raw-Space, key-up and repeat suppression, both Amiga keys, Ctrl/Alt
chords, Enter/Escape and modal guards, and random choices in a category/FAVS.
The expanded guest input.device test verifies actual raw letter/Space delivery
with ROM conversion, both Amiga observers, and all four arrows plus Shift+Up/Down
(all ten checks pass). There are now 30 native keyboard assertions. The earlier
mixed-mode test checked no arrows and missed the regression; the [fix evidence](research-results/2026-12-10-ks13-cursor-fix.json)
records the failing 0/6 cursor baseline and passing 6/6 result. Actual bitplanes capture letter/random selections and the revised footer.
Star changes still save/read back in a disposable ADF, survive F9, and leave
program/catalog banks unchanged. Normal selection redraw remains 10.240 ms in
this sample. Native adapter checks do not prove physical host/Amiga key delivery.
No large emulator, KS2.04 or AROS run was made for this change.

```sh
python3 -m unittest discover -s tests -v
python3 tools/build_ui.py --emulator --smoke
python3 tools/smoke_ui.py --favourites-write-test --output build/keyboard-navigation-ks13
python3 tools/build_ui.py --emulator
python3 tools/run_ui.py
```

The [structured result](research-results/2026-12-10-keyboard-navigation.json)
contains exact sources/builds, native assertions and timing. Physical keyboard
mapping remains a hardware check when available. ROMs stay local. Firmware,
games and the starter ZIP are unchanged.

## Interactive emulator input

Click inside the emulator window to capture input; the runner now enables
capture-on-click and full keyboard emulation. F12 opens the FS-UAE menu and
releases capture. Keyboard joystick emulation stays disabled in the runner,
so the arrows are available as Amiga cursor keys. Actual host input delivery
still needs user confirmation; native tests inject guest input-device events.
