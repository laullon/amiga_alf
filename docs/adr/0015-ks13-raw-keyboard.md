# ADR 0015 — KS1.3 raw keyboard with ROM text conversion

Status: implemented and checked on KS1.3. Date: 2026-12-10.

The user reported non-working cursor keys in the interactive emulator. A guest
input-device probe reproduced it without host keyboard mapping: all six arrow
and Shift+arrow cases were dropped in the mixed RAWKEY/VANILLAKEY window mode.
The [ModifyIDCMP documentation](https://d0.se/autodocs/intuition.library/ModifyIDCMP)
states that the mixed-mode fallback to raw special keys begins at V36. Using it
on KS1.3 was an ALF compatibility regression introduced with letter navigation.

Request only RAWKEY. Keep cursor/function/Space/Enter handling on raw codes and
convert printable keys through KS1.3 console.device
[RawKeyConvert](https://d0.se/autodocs/console.device/RawKeyConvert), using the
active default keymap. Copy dead-key context before replying to Intuition.
This replaces the input-mode choice in [ADR 0014](0014-keyboard-quick-navigation.md).
The pass-through Amiga-key observer and all game/favourite behavior remain.
No Workbench, DOS process or newer keymap.library is required.

Expand the small native test to require actual raw delivery of all four arrows
and Shift+Up/Down, alongside letter/Space conversion and both Amiga observers.
Before: cursor delivery 0/6. After: 6/6, 30 native keyboard assertions and all
38 host tests pass. Existing star persistence and F9 checks pass. No large
emulator or KS2.04 run was made. See the [structured evidence](../research-results/2026-12-10-ks13-cursor-fix.json).

The interactive runner also uses capture-on-click and full keyboard emulation
so relative mouse motion and the host Amiga-key mappings can reach FS-UAE.
F12 opens the emulator menu and releases capture. Actual host-key behavior is
left for user confirmation; the guest input path is verified independently.
