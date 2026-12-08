    # A.L.F. — Amiga Launcher for FlashFloppy

A native, bootable Amiga game browser backed by a Gotek USB library. Project started 2026-12-08. **Phase zero: feasibility research and host-only proof of concept. No bootable launcher or modified firmware is delivered yet.**

The intended experience is power on → menu → select game → reboot into game → use Gotek controls for multidisk swapping → return to menu after restart. Automatic return on warm reset is an unresolved feasibility gate.

Tentative target: Amiga 500, Kickstart 1.3, 1 MB RAM (layout unknown), OCS/68000, no HDD, ADF library, FlashFloppy, software only; Gotek MCU and installed firmware unknown. These are assumptions, not confirmed hardware facts.

## Run the proof of concept

Python 3.10+; no packages required. Run from this directory:

```sh
python3 tools/alf.py scan /path/to/USB > /tmp/alf-catalog.json
python3 tools/alf.py command select-slot 3
python3 tools/alf.py inspect-hxc /path/to/USB/HXCSDFE.CFG
python3 -m unittest discover -s tests -v
```

Scan emits a deterministic JSON inventory to stdout and never writes to the collection. Each image remains a separate entry until multidisk identity is explicitly established. The command tool prints a 512-byte Direct Access command sector as hexadecimal; it sends nothing to hardware. JSON is a desktop interchange experiment, not the Amiga wire format. `inspect-hxc` reads existing v2 slot-mode configurations without writing, reports assigned slots and cluster references, and rejects malformed/unsupported layouts. It does not verify references against the FAT volume.

The initial native C payload core is host-tested; no m68k binary or floppy transport exists yet. The C check requires a host `cc` compiler (otherwise explicitly skipped).

## Project map

- `tools/`: runnable desktop experiments; language choice remains open.
- `amiga/`: native launcher integration and build gate.
- `firmware/`: FlashFloppy integration boundary; no fork changes yet.
- `research/upstream/`: ignored read-only reference clones.
- [Requirements](docs/requirements.md), [architecture](docs/architecture.md), [research](docs/research-log.md), [roadmap](docs/roadmap.md), [progress](docs/progress-log.md), [decisions](docs/adr/README.md), [launch sequence](docs/launch-sequence.md) and [reset experiment](docs/reset-experiment.md).

No ROMs, games, artwork, firmware binaries or upstream source are redistributed by this repository. Licensing for A.L.F. is pending; upstream licenses remain applicable. See [license notes](docs/licensing.md).

## UI development in an emulator

FS-UAE is installed locally. The planned native UI test build will boot without Workbench and use a simulated library instead of Gotek communication. See [emulator testing](docs/emulator-testing.md) and `emulator/alf-ui.fs-uae`. The profile is prepared; a bootable UI image still needs to be built.
