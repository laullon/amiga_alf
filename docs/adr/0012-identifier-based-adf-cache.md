# ADR 0012 — Automatic ADF cache with identifier-based reuse

Status: implemented and emulator checked; physical qualification pending. Date: 2026-12-10.
The session-only favourite policy below is superseded by [ADR 0013](0013-favourites-and-scrolling-categories.md); the catalog-cache layout and identifier policy remain unchanged.

## Context

The user wants selecting games to feel agile on an A500, replacing the slow
Gotek display and rotary controls. Repeating catalog transfers, decompression,
parsing and a whole-cache CRC on every boot spends scarce 68000 time. After
reviewing the checksum tradeoff, the user explicitly accepted rebuilding a
corrupt cache instead of proving its entire contents unchanged on each boot.
Normal users must get automatic caching without compiling a custom launcher.

## Decision

Keep the USB catalog as the source of truth. The desktop generator labels its
canonical ALF3 bytes with SHA-256 and writes that identifier into a small ALZ2
header. ALF reads that header through the existing Direct Access/FAT path.
Matching versioned ADF metadata allows an immediate successful stop after the
first file sector; mismatches continue the same source transfer. The Amiga
does not calculate the whole source hash on cache hits.

Store prepared 74-byte records in two reserved banks of the ordinary boot ADF.
Use C for the policy, explicit layout and trackdisk adapter. Keep established
assembly/CRC paths for fresh catalog imports, transport and game verification.
ALZ2 replaces ALZ1 as the single current USB container; independent LZ4 blocks
and decoded ALF3 records remain unchanged. Upgrade the ADF and regenerate the
catalog together. Historical release archives remain unchanged until release.

Normal hits verify small metadata CRCs, source-ID equality, layout, counts,
record bounds and field validity. They do **not** calculate a whole-body CRC.
A readable printable alteration that still passes those checks can remain
undetected; the identifier proves source freshness, not body integrity.
F9 or holding the left mouse button at startup forces a full source rebuild.
Detected bad cache records/read failures trigger one bounded full-source retry.

Refreshes fully validate the imported source, normalize record padding, write
the inactive bank and compare all saved bytes after flushing/invalidation.
The committed descriptor is written and verified last. Previous committed data
and boot/program sectors are preserved. Save failure leaves the valid library
usable and reports CACHE NOT SAVED. Session favourite changes are not persisted.

## Consequences and evidence

The standard launcher creates and refreshes the cache itself; no collection
needs its own executable. An optional developer pre-filled fixture is not an
installation requirement. Ordinary ADF reads still cost time and a real hit
still needs the DA seeks/FAT header lookup. This is not an instant-boot claim.

The [implementation report](../identifier-based-adf-cache.md) records the exact
layout, recovery contract, tests and benchmark. Three KS1.3 A500/1 MB emulator
samples reached the menu in 20.675776 seconds, versus the previous strict-CRC
24.741696-second cache benchmark. A real emulated write followed by a separate
cold boot used the new bank successfully in 20.775616 seconds. These spans
exclude the real Gotek source-ID query. Physical write durability, complete
cached startup, refresh and game launch/return remain hardware gates.


The later [ADR 0018](0018-compressed-prepared-adf-cache.md) replaces the raw cache
encoding with ALFCACH3 compression while retaining this freshness/integrity policy.
