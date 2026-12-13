# Full-library genre metadata — 2026-12-11

The full imported catalog originally had no genre facts. The writer supplied
UNKNOWN for every game, so the category strip had no useful filters. The current
local library has 3,145 games: 2,901 matched genre facts and 244 unresolved entries
under OTHER. There are 17 named genres plus OTHER. ALL and FAVS remain pinned.

## Sources and matching

Used title/genre facts from [GameBase Amiga 2.0](https://gbamiga.elowar.com/)
and the [WHDLoad Database](https://github.com/MrV2K/WHDLoad-Database). The GameBase
core archive's MDB tables were extracted locally with mdb-reader 3.2.2; its
executable files were not extracted or run. The parser and full third-party
datasets remain in ignored local directories. The normal ALF build, generator
and metadata updater need no Node dependency or Amiga compiler.

| Download | SHA-256 |
| --- | --- |
| GameBase 2.0 core ZIP | `f996354f639d571393f70caa607ca5d7228f0eeebbec40e5520d61005856281f` |
| Extracted MDB | `bbd8ff649206e650e23dfbd96db62c5d80812a1bcf66d49f4271c989be7a434f` |
| WHDLoad JSON snapshot | `b980c6e0e5be049b36b198182b18f14026e0fa51e652b34f57481762d72af407` |

A local CSV maps full titles to compact uppercase categories. Matching normalizes
ASCII punctuation, articles, parenthesized annotations, release-version suffixes
and Roman sequel numbers. A matching release year narrows collisions first;
GameBase facts then take priority over WHDLoad facts. Multiple remaining genres
at the same priority are unresolved. There is no fuzzy spelling match. Detailed
source genres become broad labels of at most nine characters; RPG, platform,
fighting, pinball and shooter subgenres retain useful dedicated filters.

These are automatic metadata matches, with source/match details retained in a
private report for review. OTHER includes unmatched names and conflicting facts;
it is not a guessed genre. Future metadata improvements can refine those entries.
The category counts are in the [deployment evidence](research-results/2026-12-11-catalog-genres.json).

## Offline metadata updates for an imported library

The existing JSON `genre` field is still the ordinary authoring interface.
Imported libraries can also join a local CSV with columns `title,genre,source,
priority,year`. Lower numeric priority wins after release-year filtering; the last
three fields are optional. Keep full titles in the original import plan.

```sh
python3 tools/enrich_catalog.py build/library.manifest.json \
  build/library-plan.json build/genres.csv build/ALFCAT.BIN build/with-genres
python3 tools/prepare_adf.py build/current-tested.ADF \
  build/with-genres.BIN build/with-genres.ADF
```

The first command writes a new manifest, BIN and matching report. It validates
the existing packed source, count, record order and every launch identity. Only
genre/year/default-favourite metadata is replaced; disk fingerprints remain
unchanged. This avoids rereading thousands of unchanged game disks for a metadata
edit. After replacing ADF content, use `write_catalog.py` to regenerate the disk
fingerprints instead. Keep backups before installing the new matched pair.

Use the current tested ADF as prefill input to retain its independent saved
favourite pages. The genre update changes the source identifier; the prepared
cache is rebuilt with that same identifier. New game filenames, launch targets,
firmware, native code and cache formats remain unchanged.

The later [physical timing ledger](hardware-results/2026-12-13-saved-library-timing.md)
records 28.96 seconds and refines the priorities below.

## Verification and next performance work

All 49 host tests pass. The new tests cover year disambiguation, conflicting
facts, launch-identity rejection, retained fingerprints, source-ID changes and
preserved preference bytes. Every actual prepared record was compared with the
production C parser. The installed ADF/catalog were byte-verified, configuration
was unchanged and disk18 was successfully ejected. The user's saved-favourite
region survived byte for byte. Genre browsing still needs the real Amiga check.

The user reported approximately **30 seconds** loading the previous full-cache
build. The measurement start/end and F10 breakdown were not supplied, so this
is an approximate hardware baseline, not a phase benchmark. The genre update
keeps the same 232,730-byte prepared body and should be measured separately.

A host size experiment compressed the genre-enriched prepared records with the
existing LZ4 packer: **232,730 to 109,102 bytes**, about 53% fewer bytes. This is a
size experiment; the current cache remains uncompressed. Next, measure the F10
saved-library phases, then benchmark compressed prepared-record loading on a
small KS1.3 fixture before a full-count run. Compare disk time, decrunch/validation,
RAM and total startup. Preserve identifier-based freshness and the accepted
no-whole-body-CRC policy. A smaller file alone does not establish a faster boot.
