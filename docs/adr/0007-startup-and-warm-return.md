# 0007 — Static startup and explicit warm return

Date 2026-12-09. Status accepted for the power-on test and experimental for warm return.

Use FlashFloppy's static startup configuration to mount the same launcher ADF after each Gotek power-on or media initialization. Keep the launcher in the directory that holds the per-game subfolders so existing relative Direct Access selection works.

For a simpler warm return, prototype an explicit **Load Startup** command in the native FlashFloppy eject menu. Reusing the firmware's startup path preserves its existing configuration and file handling. An intentional command avoids guessing based on normal game disk traffic. The current prototype still relies on the user to restart the Amiga after the Gotek mounts the launcher.

Keyboard-only return remains part of R5. The stock path and explicit shortcut have separate test gates from automatic detection. See the [boot and return guide](../boot-and-return.md) and [reset experiment](../reset-experiment.md).
