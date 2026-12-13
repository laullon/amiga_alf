# Local emulator testing

The emulator and official builds share the same catalog parser, UI model and renderer. Original layout reference: [alf-library.png](screenshots/alf-library.png). Local coverage uses FS-UAE 3.2.35, a PAL A500 with 512 KiB Chip + 512 KiB slow RAM and private Kickstart 1.3 / 2.04 ROMs. No ROMs are included in Git or packages.

## Interactive UI

```sh
python3 tools/build_ui.py --emulator
python3 tools/run_ui.py
python3 tools/run_ui.py --kickstart .local/roms/kick37175.A500
```

The emulator profile boots `build/ALF-emulator.adf` without an HDD or Workbench. `emulator/catalog.txt` contains illustrative ALF3 records; it has no game files. An optional `--catalog-fixture path/to/catalog.txt` build argument replaces that fixture. Selection shows a simulated launch dialog. The official build has neither fixture fallback nor simulator dialog.

## Afterglow preview

![Afterglow loading in FS-UAE](screenshots/afterglow-loading.png)
![Afterglow library animation in FS-UAE](screenshots/afterglow-library.gif)

Run these commands from the project root with your local Kickstart 1.3 ROM.

```sh
python3 tools/build_ui.py --emulator --splash-preview --catalog-fixture emulator/afterglow.txt
python3 tools/run_ui.py --splash-preview
```

The preview animates the counter up to the number of sample titles and waits at the sunset. Press Enter, Space or click to continue. The hardware build uses actual loading progress and continues automatically. Neither the sample catalog nor the emulator contains game disks. Enter or double-click on a title to open a simulated launch dialog. A single click selects. Two clicks on the star column toggle the favourite twice without launching. F9 and F10 still rebuild the library and open diagnostics even though the compact footer omits those hints.

The [still image](screenshots/afterglow-library.png) and animation use native 320×256 bitplanes. The loop combines one idle menu with 64 samples of the Copper colour registers, taken every second PAL frame in a temporary emulator build. Five groups of stars brighten at different times. The horizon, tabs, favourite markers and game text should stay steady.

Press **Left** from ALL to wrap to [STRATEGY](screenshots/afterglow-genre.png). **Right** returns to ALL and restores the first group of genres. Click the pink arrow at the right edge to pan the tabs while keeping your game selected. Click a genre to apply it.

With ALL selected, check that the ninth game fits above the footer with its full title, genre, year and two-digit disk count. Press **Down** to reach game ten and scroll the list. **Shift+Down** advances a page of nine games. **Space** toggles a star and **F1** opens favourites. A letter cycles matching games and either Amiga key picks a random game.

The screenshots show native FS-UAE frames under Kickstart 1.3. Compare the [previous menu](screenshots/alf-game-deck.png) and [Copper Dreams splash](screenshots/alf-loading-feedback.png).

## Scripted screen checks

```sh
python3 tools/build_ui.py --emulator --smoke
python3 tools/smoke_ui.py
python3 tools/smoke_ui.py --kickstart .local/roms/kick37175.A500
```

Two splash checkpoints capture the actual per-line Copper palette and moving text strip. The test requires both to change. Two idle menu captures must have identical bitplanes and different star and water colours at visible pixels. The harness also captures selection, the launch dialog, dismissal, favourites, empty lists, mouse selection, scrolling and the final catalog entry. The final checkpoint verifies the complete count and last game ID, including values above 255. Pixel comparisons check that panning changes only the genre strip, moving between visible games changes only the two affected rows, closing the dialog restores the previous frame and starring changes just the star and save notice. The smoke also requires delivery of the VBlank signal to the UI task. Captures and scanline timings stay under ignored `build/`.

## Runtime failure path

```sh
python3 tools/build_ui.py --emulator --smoke --probe
python3 tools/smoke_ui.py --probe
python3 tools/smoke_ui.py --probe --kickstart .local/roms/kick37175.A500
```

This emulator-only mode links the official transport. An ordinary ADF gives no Direct Access status: no selection may be sent, the original disk must remain readable and dismissing the error must restore the menu. The same mode benchmarks 255 real pacing waits (without drive-pin pulses) with the splash active and inactive, and a real first-cylinder CRC. Fixed PAL A500 budgets catch animation-induced wait inflation and slow checksum loops. These are isolated CPU/wait timings, not end-to-end USB or successful game launch timings. Passing these budgets does not establish a safe interval between every physical STEP pulse: an aggregate wait benchmark can miss a short wait at a beam-counter rollover. The earlier elapsed-line implementation passed here and then failed on the Gotek; the runtime now uses the previously hardware-tested observed-transition wait. It does not claim successful Gotek emulation. Startup uses the fixture explicitly; the official build always reads its USB catalog.

## Limits

The emulator verifies native graphics, input adapters, state transitions and negative transport behavior. Physical joystick/mouse delivery, CRT appearance, positive Direct Access commands, game launch, disk swaps and return still need the real Amiga/Gotek. The hardware diagnostic/timing/boot-target build matrix has been removed. See the [first-tester guide](first-test-guide.md) for the current hardware workflow.

## Large-library coverage

The model and streaming parser have host checks at 4,096 entries, record/sector boundaries, capacity overflow and IDs crossing 255. A generated emulator-only fixture can be supplied through `--catalog-fixture`; the smoke runner checks the actual last ID and captures the bottom of the native list. Full metadata still needs the ordinary USB reader on real hardware. Large-directory selection also needs hardware coverage; ordinary FS-UAE cannot model FlashFloppy's native sort arena.

The probe smoke also allocates and frees the actual DMA-sized Chip RAM buffer while the parsed-record allocation and splash are active. This checks concurrent memory headroom without pretending to exchange Direct Access data.

## MFM assembly and timing reports

Probe smoke builds now link test-only C reference codecs and a register/stack
ABI gate beside the shipping assembly backend. Synthetic Python/binascii
vectors exercise rotations, corrupt/truncated fields, odd payload addresses,
canaries and random command encodes. Timings compare the same Chip RAM
capture with the splash active and ended. Command timing averages eight
encodes. The smoke checks exclusive ledger totals, both F10 pages and exact
menu restoration, retaining `mfm.json` and `profiles.json` beside captures.
Normal hardware images contain neither the corpus nor the C oracle.

See the [current measurement report](mfm-timing-results.md) for exact coverage
and limits. The user requested real hardware next; no further KS2.04 run was
completed for the final full-library build. Emulator startup totals include
diagnostic workloads and the simulated wait; they are not USB timings.

## Scanner/parser comparisons

Probe smoke builds also compare a frozen old ALF3 parser with the optimized
one using the same 512-byte feeds and record allocation. Native malformed
records, canaries and helper ABI checks run before the timed full-catalog
comparison. Record CRCs must match. The parser checkpoint writes `parser.json`;
its timing excludes clearing/comparison work. MFM checks include ID mutations
and a valid sector beyond the 65,536-word DBEQ chunk boundary. See the
[scanner/parser report](scanner-parser-optimization.md) for the latest KS1.3
results and hardware copy. No new KS2.04 run was made for this update.

## Compressed fixtures

The fixture argument remains an ALF3 authoring text file, but the builder now
packs it before embedding it. Normal and probe emulator images use the same
ALZ2 consumer/decruncher as hardware. Probe smoke runs native LZ4 overlap,
alignment, corruption, CRC and ABI cases, then compares every populated record
checksum against the reference parser. `parser.json` identifies the distinct
timing scopes: old plain parser only versus the complete new packed pipeline.
Ledger version 2 separates unpack/CRC/parser time and expanded/compressed bytes.
See the [compression report](compressed-catalog.md); do not interpret diagnostic
startup TOTAL as a predicted physical load time.

## Prepared records read from ADF sectors

```sh
python3 tools/build_ui.py --emulator --smoke --adf-cache-benchmark
python3 tools/smoke_ui.py --adf-cache-benchmark --output build/cache-hit-ks13
python3 tools/smoke_ui.py --adf-cache-benchmark --adf-cache-write-test --output build/cache-write-ks13
python3 tools/smoke_ui.py --adf-cache-benchmark --image build/cache-write-ks13/writable-cache.adf --output build/cache-written-cold-ks13
```

This emulator-only mode seeds 4,096 synthetic prepared records outside the
executable. It uses the official cache controller and KS1.3 trackdisk adapter,
100% floppy speed, normal splash and no artificial read delay. The source
callback supplies the fixture identifier; it does not emulate positive Gotek
Direct Access or its real source-ID lookup time. Every loaded byte is dumped
and independently compared on the host. A host checksum is outside guest timing;
normal cache hits execute no whole-body CRC in the guest. All native target
bindings, canaries and 1,123 post-timer helper checks must pass.

The optional write test resumes after UI checks, writes/verifies the inactive
bank and inspects actual ADF changes on the host. It enables FS-UAE writable
images only on a disposable output copy. The next command starts a separate
process with that written image; the newest committed bank must load correctly.
These are emulator persistence checks, not physical Gotek power-loss tests.

See the [current implementation and measured 20.676-second cache segment](identifier-based-adf-cache.md),
[original 28.797-second proof](adf-cache-benchmark.md) and
[strict-CRC 24.742-second C optimization](adf-cache-c-optimization.md).
The ordinary eight-entry UI smoke also forces F9 reload and verifies the
restored initial menu. No new KS2.04/AROS run is required for these checks.

## Saved favourites and category overflow

The default eight games use cached row images and leave the ninth game slot empty. The 12-game, nine-genre Afterglow fixture below exercises both scrolling axes and draws each row directly. Host tests cover large catalogs.

The overflow run checks horizontal scrolling, wraparound, the pinned
Favourites view, a background save with concurrent selection redraws, actual readback
and F9 with retained stars. The worker's main-task snapshot has a revision so
edits during a save remain pending. A private KS1.3 task owns its reply port.

```sh
python3 tools/build_ui.py --emulator --smoke --catalog-fixture emulator/afterglow.txt
python3 tools/smoke_ui.py --favourites-write-test --output build/favourites-write-ks13
python3 tools/smoke_ui.py --image build/favourites-write-ks13/writable-favourites.adf --expect-saved-favourites --output build/favourites-cold-ks13
```

`features.json` records native assertions, category counts/positions, startup
and saved generation, concurrent redraw count/maximum time and save duration.
Only the write-test copy uses direct FS-UAE ADF writes. Other smoke output uses
a private emulator base directory. The host inspects the actual settings regions
and unchanged boot/code/cache banks. The fresh-process run must load the saved
second-game override before any input. See the [feature report](favourites-and-categories.md).

## Letter, Space and Amiga-key checks

Use the standard eight-game fixture. The ordinary UI smoke now captures
`letter-jump` and `random-jump` and records 30 keyboard assertions in
`features.json`. It exercises the shared mapped-text/raw-key dispatcher,
including filtered selection, repeats/chords, Space without launch and modal
Enter/Escape behavior. A guest input.device check verifies mapped letters/Space
reach the window and both Amiga modifiers reach the pass-through observer.
Host cases cover the largest IDs; no large native run is needed. See the [keyboard report](keyboard-navigation.md). These adapter
checks retain the existing limitation on physical host key delivery.

## KS1.3 cursor regression check

The interactive user found that mixed RAWKEY/VANILLAKEY suppressed arrows under
KS1.3. Routine eight-game smoke now requires real input.device delivery of all
four arrows and Shift+Up/Down (`cursor_delivery = 63`), plus raw letter/Space
ROM conversion and both Amiga observers. `cursor_*` fields record the received
raw codes. Native keyboard assertions total 30. See [ADR 0015](adr/0015-ks13-raw-keyboard.md)
and the [before/after record](research-results/2026-12-10-ks13-cursor-fix.json).
The interactive runner captures on click and enables full keyboard emulation;
F12 opens the menu/releases capture. Automated smoke keeps host capture off.

## Compressed prepared-cache checks

Use a small native fixture before large performance comparisons:

```sh
python3 tools/build_ui.py --emulator --smoke --adf-cache-benchmark \
  --adf-cache-games 8 --adf-cache-mode lz4
python3 tools/smoke_ui.py --adf-cache-benchmark --adf-cache-write-test \
  --output build/cache-small-check
```

The host decodes the actual ADF directory, checks every native loaded record and
launch target, then checks the C writer's persisted inactive bank. Use `--image`
with the resulting writable-cache.adf for a fresh-process reload. The same runner
handles raw and compressed caches and selects the newest committed bank.

For a controlled full-library comparison use `--adf-cache-catalog` with a verified
ALFCAT.BIN and compare `--adf-cache-mode raw` against `lz4`, preserving each output
before rebuilding. Keep program bytes, preference snapshot and 100% floppy speed
identical. The source identifier is mocked in these fixtures, so real Gotek query
cost remains a separate hardware measurement. Only local KS1.3 was used for the
[compressed-cache experiment](compressed-adf-cache.md).
