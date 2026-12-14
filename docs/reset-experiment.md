# Reset observability experiment plan

> Development history. For the current setup, controls and return procedure, use the [first-tester guide](first-test-guide.md).

Date: 2026-12-08. Status: automatic detection is proposed; no physical signal captures or detector implemented.

The user verified an intentional software reset into a selected ADF on real hardware. Detecting player-initiated resets remains a separate experiment. See [the reboot instructions](gotek-test.md#reboot-into-the-selected-adf).

Purpose: determine whether a software-only Gotek can distinguish player reset from ordinary game floppy activity while allowing the launcher's own reboot to boot a game. Slot-zero startup only covers firmware/media initialization; do not treat it as an Amiga reset detector.

The [boot and return guide](boot-and-return.md) covers stock power-on setup and an experimental explicit warm-return shortcut.

## Test matrix

| Event | Gotek power state | Expected user outcome | Evidence required |
|---|---|---|---|
| Complete machine power cycle | Falls and returns, to confirm | Menu | Supply behavior, selected image and boot result |
| Launcher-triggered reboot | Retained | Selected game | DA exit, selected disk, boot result |
| Ctrl–Amiga–Amiga during game | Retained | Menu | Floppy signal/activity trace and independent reset timestamp |
| Reset mechanism that retains drive power | Retained | Menu | Describe mechanism; compare with keyboard reset |
| Game idle/motor-off, loader retry, seek-to-zero, disk swap | Retained | Continue game | Negative traces; no false menu selection |
| USB removal/reinsertion | Describe separately | Defined recovery | Do not label media initialization as system reset |

Start with a legally available test disk and a small set of user-owned games with different loaders. Include multidisk transitions and save writes. Repeat events across games, idle durations and disk states. A detector candidate needs repeatable separation and negative evidence; passing a few games does not guarantee arbitrary-game compatibility.

Phase zero can specify events and review firmware paths without hardware information. Before real captures, confirm installed FF version, MCU/board, power wiring, RAM layout and available observation method. Passive external capture equipment is optional research equipment, not a proposed permanent modification; hardware connection would require a separately agreed setup. A firmware logging build would require target identification and separate flashing authorization.

If no reliable event source is found, record that R5 is unsatisfied. Discuss manual slot-zero return or a changed hardware constraint explicitly; do not silently substitute either for the requested automatic behavior. No capture request is blocking the current host-side work.
