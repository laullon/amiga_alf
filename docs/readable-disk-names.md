# Readable game disk names

The host tools accept readable ADF filenames inside each short game folder:

```text
ALF/
├── ALF.ADF
└── GAME1234/
    ├── D1 Full Game Name.adf
    └── D2 Full Game Name.adf
```

There are no added brackets. The importer uses the full source title, independently
of the menu's 23-character title. It removes FAT-forbidden punctuation, normalizes
to printable ASCII and limits each filename to 255 characters. A set of ten or
more disks uses `D01`, `D02`, … so alphabetical order still starts with disk one.
Do not change that order or put extra selectable files inside a game folder.

## Why the Amiga records stay small

ALF's folder launch selects the short folder and verifies the mounted boot disk
by its existing two content fingerprints. It never sends the long disk filename
through the Direct Access command. FlashFloppy enumerates and sorts the files
inside that folder. No new firmware, Amiga assembly or larger runtime record is
needed. Root launches without a folder still require a real uppercase 8.3 name.

The manifest lists **actual physical names**, for example:

```json
{
  "directory": "/path/to/USB/ALF",
  "games": [
    {
      "title": "Full Game Name",
      "folder": "GAME1234",
      "disks": ["D1 Full Game Name.adf", "D2 Full Game Name.adf"],
      "boot_key": "D01.ADF"
    }
  ]
}
```

`boot_key` is a stable short record/favourite identity for a folder launch. It
is **not** the FAT-generated short alias and need not exist as a physical file.
New long-name imports default to `D01.ADF`. Existing short-name manifests retain
their original first filename. The migration tool explicitly retains that old
key, preserving favourite identities and byte-identical catalog records when
only filenames change. Keep the key stable when editing physical names later.
The generator opens and fingerprints the actual filenames in `image`/`disks`.

## Migrate an existing imported library

Keep the original import report and current manifest locally. First create a
read-only plan, then apply it in a separate invocation:

```sh
python3 tools/rename_library.py build/rename-plan.json \
  --report build/library-plan.json --manifest build/library-plan.manifest.json
python3 tools/rename_library.py build/rename-plan.json \
  --apply --manifest build/readable-library.manifest.json
python3 tools/write_catalog.py build/readable-library.manifest.json build/ALFCAT.BIN
```

Back up the launcher, catalog, configuration, report and manifest before applying.
The migration changes only filenames in the installed library, never the source
collection. It validates every path and conflict before its first rename. It
hashes each current ADF, syncs its intent to the local JSONL journal, renames in
the same folder, then checks size and modification time. It does not reread a
second full hash after the rename. Current game saves are retained; the original
import's old content hash is not assumed to describe later saves.

Rerun the same apply command to resume. After an interrupted rename, its current
hash must match the saved intent before the tool proceeds. A conflicting target,
missing file or changed journaled content stops the operation without overwriting
that file. Keep the plan and adjacent `.journal.jsonl` on the computer. To reverse
the names, with unchanged game bytes:

```sh
python3 tools/rename_library.py build/rename-plan.json \
  --rollback --manifest build/restored-library.manifest.json
```

Generate the catalog from the resulting manifest, install it with the matching
launcher and safely eject the USB. Reuse the resulting manifest for later edits;
its physical names now differ from the original import report.

## Verified source and remaining hardware check

FlashFloppy v3.44, commit `830edcda740a1582d3dc76e0ee774b71ad400053`, enables long
filenames with `FF_USE_LFN = 1`, `FF_MAX_LFN = 255` and `FF_LFN_BUF = 255` in
[src/fatfs/ffconf.h](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/fatfs/ffconf.h#L112).
Its [native directory implementation](https://github.com/keirf/flashfloppy/blob/830edcda740a1582d3dc76e0ee774b71ad400053/src/main.c#L722)
uses `fname`, sorts the full filename case-insensitively and stores the full name. ALF's own `amiga/flashfloppy/transport.c` chooses `target->folder`
when present. These are source-verified facts. Host tests establish unchanged
canonical records, ordered names, case-collision rejection, resume and rollback.
Physical first-disk insertion and multidisk switching with the new names still
need the user's Amiga test; ordinary floppy emulation does not model this Gotek
folder interaction.
