# Local emulator testing

Decision date: 2026-12-08. FS-UAE 3.2.35 is installed at `/Applications/FS-UAE.app`; confirmed from its application metadata. It was missed by the earlier PATH-only executable check. The native image builds and boots with Commodore Kickstart 1.3 and the internal AROS replacement ROM; see [current UI results](ui-prototype.md).

## What the emulator can establish

Run the actual native Amiga UI from a self-booting ADF, without Workbench or an emulated HDD. Test layout, fonts, artwork, scrolling, keyboard/joystick/mouse navigation, favourites interaction and memory use with representative catalogs. Start with A500/68000/OCS and the tentative 1 MB baseline. The supplied profile uses 512 KB chip plus 512 KB slow RAM, a conservative provisional split rather than a claim about the user's machine. Later compare 512 KB and 1 MB chip-memory variants, PAL/NTSC and representative input mappings.

These are emulated-machine tests; real display appearance, timing and controls still need hardware verification.

## Keep the UI independent of the Gotek

One native UI should consume a library/session interface with two implementations:

- Emulator build: deterministic sample titles and original/generated placeholder art on the launcher disk or linked into the executable. Simulate empty/large catalogs, slow responses, errors, favourites and multidisk descriptions. Selecting a game produces a clearly labeled simulated selection result and returns to the menu. It must not issue DA commands or claim the game booted.
- Hardware build: use actual FlashFloppy communication and persistent metadata after its transport/readiness gates pass.

Reuse UI drawing, input, catalog navigation and state transitions across both builds. A desktop recreation of the screen would not replace the native emulator test. Mocking the library service does not emulate FlashFloppy's wire protocol.

Ordinary FS-UAE ADF emulation does not establish a connection to a physical Gotek or its USB filesystem. No DA-capable emulated Gotek integration has been verified. Use the actual A500/Gotek for command transport, remount timing, physical disk swapping and automatic-reset-return qualification. A simulated reset/menu transition tests UI behavior only.

## Local profile and launch

`emulator/alf-ui.fs-uae` loads `build/ALF-UI.adf`, built by `tools/build_ui.py`. Use a local copy of the Commodore Kickstart 1.3 ROM outside the repository and select its file explicitly.

From the project directory, with the image built and your ROM available, run

```sh
python3 tools/run_ui.py --kickstart /absolute/path/to/kick34005.A500
```

Keep generated images under ignored `build/`; keep machine-specific paths out of the committed profile. User-installed emulator preferences and ROM libraries were not modified.

## First UI milestone

The bootable disk and its native input adapters have been tested under A500/AROS and A500/Kickstart 1.3. Physical keyboard, mouse and joystick delivery still need testing. Record emulator version, ROM revision, memory configuration, screenshots, input behavior and memory measurements as tests expand.

## Sources

Consulted 2026-12-08: [FS-UAE features](https://fs-uae.net/features/) (Amiga models, ADF support and emulated joystick), [getting started](https://fs-uae.net/docs/getting-started/) (A500/KS1.3 setup), [chip memory](https://fs-uae.net/docs/options/chip-memory/), [slow memory](https://fs-uae.net/docs/options/slow-memory/), [Kickstart file](https://fs-uae.net/docs/options/kickstart-file/), [floppy drive zero](https://fs-uae.net/docs/options/floppy-drive-0/) and [keyboard shortcuts](https://fs-uae.net/docs/keyboard-shortcuts/). The profile was tested on the locally installed FS-UAE 3.2.35.
