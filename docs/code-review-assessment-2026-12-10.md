# Assessment of the supplied performance review

Date: 2026-12-10. Requested by the user; independently assessed by a subagent.
The supplied review targets commit `049581c6983496ce35bd1247f5f715bbecc3f523`.
The assessment used that local Git revision, separately from the timing and
assembler implementation being developed in the working tree. No proposed
optimization was applied solely because it appeared in the pasted review.

## Findings and decisions

| Priority | Finding | Decision |
| --- | --- | --- |
| High | The runtime cost ranking is unsupported. Existing emulator results show about 1.22 seconds for eight-sector C MFM decoding, 189 ms for command encoding and 10.6 seconds for full parsing/setup. They do not establish hardware latency as dominant or parsing as the cheapest operation. | Finish the exclusive hardware ledger before ranking the unresolved 160-second load. |
| High | Removing `WaitBlit()` is not justified. `paint_row()` calls `RectFill()` and text drawing through graphics.library. `init_rows()` changes the shared bitmap's plane pointers between drawing operations. The review does not establish that those operations have completed synchronously. | Keep synchronization. The 3,145-game catalog already bypasses tile creation above eight games. |
| Medium | `next_cluster()` really rereads FAT metadata into a scratch block that data reads overwrite. A separate 512-byte last-FAT-sector cache could retain it across data-window changes. | A valid measured follow-up. Record actual FAT LBAs and avoided commands before claiming a large saving. |
| Medium | Data extraction really occurs twice in the baseline: CRC, then payload copy. However, the scanner already returns on the first valid match, and ordinary sector reads already skip status interpretation. | Implement fused MFM decode/CRC/copy and an advancing cursor. Do not duplicate existing early-return or status separation. |
| Medium | A decoded eight-sector cache can save repeated decoding, but eager filling processes unused sectors on sparse metadata reads. A one-window LRU still evicts alternating FAT/data windows. | Start with the cursor and fused kernel. Reconsider lazy decoded caching using the hardware counters. |
| Low | Filtering and redraw descriptions overstate existing work. Favourite changes rescan the actual catalog only while FAVS is selected. Tabs redraw only on filter changes; Play redraws on an empty/nonempty transition. Full-list and visible-row comparison paths are alternatives. | No extra UI/filter caches without timing evidence. |

## FAT workload context

The launcher searches one file, `ALFCAT.TXT`, in the USB root and reads its
cluster chain. It does not walk the 3,145 game directories at startup. Root
search is bounded to 128 sectors: 2,048 raw directory slots, including deleted
and long-name slots.

With the recorded 32 KiB allocation units, the 224,021-byte catalog occupies
seven clusters and needs six file-chain transitions. A last-FAT-sector cache
can avoid repeated metadata transactions when those cluster entries share a
FAT sector. Five hundred and twelve short entries fit within one such root
cluster; the review's example does not itself imply repeated FAT lookups.
Fragmentation, long-name slots and the real file position need observation.

## Technical corrections

- MFM scanning advances 16-bit words. CRC validation is selective after a
  matching valid ID, rather than applied to every sync candidate.
- A data field covers 515 decoded bytes: mark, 512-byte payload and two CRC
  bytes. Three preceding A1 sync bytes also contribute to the CRC.
- `alf_da_decode()` is a small signature/field extraction routine, not another
  complete MFM decode of 512 bytes.
- Game-image fingerprint checks happen after Play and cannot explain catalog
  startup time.
- Builder SHA/fingerprint caches are per invocation, not persistent between
  packaging runs.
- Allocations are bounded and few, but `AllocMem()` is used for catalog,
  bitmap and DMA buffers; claiming no heap fragmentation is too strong.
- The shared raw-capture/boot allocation is 17,408 bytes (17 KiB).

## Reproducible evidence

Inspect the reviewed files using `git show 049581c:PATH`:

| File | Relevant baseline functions |
| --- | --- |
| `amiga/src/alf_fat32.c` | `next_cluster`, `read_file`, `alf_catalog_read_stream` |
| `amiga/src/alf_mfm.c` | `read_sector`, `alf_mfm_sector`, `alf_mfm_status` |
| `amiga/src/alf_da.c` | `alf_da_decode` |
| `amiga/flashfloppy/transport.c` | `read_usb_sector`, `verify_game_disk` |
| `amiga/ui/model.c` | `refresh`, `alf_ui_action` |
| `amiga/ui/main.c` | `paint_row`, `init_rows`, `redraw`, `remember_display` |
| `tools/build_ui.py` | `disk_sample`, `read_game_catalog` |

The [performance log](catalog-loading-performance.md) records the existing
measurements and their limits. The [assembler plan](68000-assembly-plan.md)
sets correctness gates. Nothing in the supplied review justifies changing
CRC validation, capture freshness, STEP delays or established blitter waits.
