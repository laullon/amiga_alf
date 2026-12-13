# ADR 0018 — Compressed prepared ADF cache

Status: implemented and verified on host/KS1.3; physical timing pending.
Date: 2026-12-13.

The 28.96-second physical startup spends 13.34 s in the broad ADF-read bucket.
The user requested a compressed ADF trial. Keep the existing prepared records,
source-ID freshness policy, independent preferences and verified inactive-bank
transaction. Compress independent 16 KiB blocks using the existing bounded LZ4
decoder. A compact C encoder performs infrequent on-Amiga saves.

Use one current cache version, ALFCACH3, with a sector-checked block directory
inside the metadata CRC. Permit raw storage when compression cannot save sectors
or save workspace is unavailable. Unsupported old cache metadata causes a normal
source refresh. Do not retain an ALFCACH2 decoder or change the ALZ2 USB format.
Do not add body CRC work to cache-hit loading. Preserve framing/output bounds,
record checks, source refresh and F9 recovery.

Borrow bounded workspaces instead of enlarging the task stack or keeping another
whole catalog in RAM. Decode directly into the native record array. Preserve
current saved favourites when replacing the program via an explicit desktop
preference overlay. The updater never copies old code or cache banks from that
donor. The one official runtime remains universal.

Run small native checks first, then compare the real full catalog with identical
program/preferences and ordinary 100% floppy emulation. The 3,145-game pair
measured 23.375 to 19.024 s, including 2.229 s decompression. The real Gotek ID
transaction is excluded. On-Amiga compression produces a somewhat larger stream
than desktop prefill; both save/load/reboot paths pass. Physical timing remains
the next evidence gate. See the [implementation and measurements](../compressed-adf-cache.md).
