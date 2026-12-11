# ADR 0016 — Readable disk names with stable folder identities

Status: implemented and host-tested. Date: 2026-12-11.

The user wants `D1 Full Game Name.adf`, without added brackets, on the Gotek
selector. Use the full source title for physical filenames and keep per-game
folders short. Pad disk numbers only for sets of ten or more disks.

Folder launches already select the folder, not the file. Keep the existing
74-byte runtime/cache records, ALF3/ALZ2 formats and short favourite identities.
The host manifest names the physical files; an optional short `boot_key` retains
the old record identity. It is not a guessed FAT alias. Root launches still
require an actual short filename. No Amiga/runtime or firmware change is needed.

New imports use readable names. Existing installed copies can be renamed using
an immutable local plan and SHA-256 intent/completion journal with resume and
rollback. Original collections are untouched. Regenerate from the new manifest
and keep backups locally. If only physical names change, the canonical catalog
identifier stays the same. Actual game-byte changes still affect fingerprints.

Provide a separate optional Python-only desktop prefill tool for advanced use.
Normal users can still let the universal ADF create its cache automatically;
there is no new compiler requirement. Preserve independent settings bytes in
its input ADF and write a separate output.

See the [filename evidence and migration guide](../readable-disk-names.md) and
[cache prefill instructions](../identifier-based-adf-cache.md#optional-desktop-prefill).
Host tests compare preparation against the actual C parser/cache loader, and
check unchanged launch records, filename ordering, path/conflict rejection and
rename recovery. Physical long-name insertion, swapping and saved-cache reuse
remain hardware qualification tasks. The release starter ZIP is not rebuilt.
