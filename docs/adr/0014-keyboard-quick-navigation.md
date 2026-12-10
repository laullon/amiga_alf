# ADR 0014 — Quick keyboard game navigation

The mixed RAWKEY/VANILLAKEY input-mode choice below is superseded by [ADR 0015](0015-ks13-raw-keyboard.md) after the user found a KS1.3 cursor-key regression. Controls and model behavior are unchanged.

Status: implemented; host and eight-game KS1.3 emulator checks pass. Date: 2026-12-10.

## Decision

The user requested letter jumps, Space to mark favourites and the Amiga key to
choose a random game. Letters and digits select the next matching title initial
inside the active category/FAVS, wrapping once. Repeating a letter cycles its
matches without sorting or changing the catalog. Space replaces F as the star
shortcut, freeing every letter for navigation. Enter/keypad Enter, PLAY and
joystick fire retain launch behavior. F1/F9/F10 retain their existing functions.

Either Amiga key selects another position in the filtered list when at least
two entries exist. It never launches. An empty/single-entry list needs no random
move. A small xorshift state, mixed with input-time VBlank/beam timing, and a
16-bit multiply avoid allocation and division in the selection path.

Use Intuition RAWKEY plus VANILLAKEY, so printable characters follow the active
keymap instead of a hardcoded physical keyboard layout. Raw events retain special
keys. KS1.3 filters standalone Amiga modifiers before window delivery, so a
pass-through input.device observer counts those presses before Intuition.
Only UI context changes selection; a small assembly register bridge connects
the input-handler ABI to the C observer. Suppress Space/Amiga repeats and ignore navigation
under Ctrl/Alt/Amiga chord qualifiers. New jumps do nothing in dialogs or F10.
The model reuses existing viewport reveal and incremental redraw rules.

## Validation and limits

The [implementation/test record](../keyboard-navigation.md) covers case folding,
cycling/wrap, missing letters, filtered jumps/random choices, highest game IDs,
empty/single-entry lists, modal guards and repeat/qualifier handling. Routine
emulator checks use only eight games; large boundaries stay on the host. Native
adapter tests do not establish physical keyboard delivery or host key mappings.
Catalog/cache/settings formats, firmware and game disk operations are unchanged.
