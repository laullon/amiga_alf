# Saved-library startup on the real Amiga — 2026-12-13

The user's F10 photograph reports **28.96 seconds** and the saved-library startup
title. All 20 manually transcribed phase values sum to exactly 1,448 nominal
20 ms ticks. See the [complete ledger](2026-12-13-saved-library-timing.json).
The original photograph stays outside the repository; its SHA-256 is recorded.

This measurement begins immediately before splash setup and ends after the first
menu draw and WaitBlit. It excludes boot loading, screen opening and other work
before `alf_profile_begin`. It replaces the earlier approximate 30-second report
with an exact displayed startup result. A repeated-run range is still unknown.

The assumed workload is the last deployed 3,145-game genre build. The photograph
does not show a game count, source identifier or build revision. It also does not
establish category navigation, game launches, return, or transport-error counts.
Those remain separate results to collect.

## Reconciled costs

| Exclusive phase/group | Seconds | Share |
| --- | ---: | ---: |
| ADF READ / CACHE | 13.34 | 46.1% |
| MODEL / SPLASH END | 5.86 | 20.2% |
| Both seeks, to 255 and back | 2.74 | 9.5% |
| Status and data capture | 2.54 | 8.8% |
| RECORDS / PARSER | 1.92 | 6.6% |
| Remaining phases | 2.56 | 8.8% |
| **Total** | **28.96** | **100%** |

FIRST MENU DRAW is 0.24 s. LZ4 DECRUNCH and BLOCK CRC32 are both 0.00 s, as
expected on the current uncompressed saved-cache path. On a hit, the
RECORDS / PARSER phase brackets `alf_cache_valid_prefix` in
`amiga/src/alf_catalog_cache.c`: it is bounded validation of prepared records.

The ledger is exclusive. `alf_profile_enter` charges the elapsed interval to the
previous active phase and nested scopes restore their parent. Interrupts and
scheduler waits remain included. The exact reconciliation is an accounting check,
not proof that each phase represents CPU work alone or that the transport had no
errors.

## What the broad buckets contain

`amiga/flashfloppy/cache_disk.c` charges each ordinary ADF read DoIO to
ADF READ / CACHE, including reads issued while restoring saved preferences.
The same phase is also used for the launcher's fresh boot-sector read. Thus
13.34 s cannot be treated as an isolated prepared-body transfer benchmark.

MODEL / SPLASH END accumulates two scopes in `amiga/ui/main.c`: binding catalog
records to UI/launch structures and restoring/applying favourite overrides;
then `alf_ui_init`, the initial displayed-state snapshot, optional small-library
row tiles, splash teardown and palette restoration. Nested ADF reads are charged
to the ADF bucket. Device lifecycle/control waits and all other unclassified work
inside those scopes remain charged to MODEL. The full catalog skips row tiles
because `init_rows` returns for more than eight games.

A valid preference root causes a lookup for every game. The current path creates
and checks a 16-byte identity, computes a CRC-based hash, uses modulo/index
arithmetic, and probes the exact-key table. This is a plausible contributor on a
68000. The photo does not isolate its cost. Category deduplication/sorting and
binding are other candidates; assigning the whole 5.86 s to any one would be
unsupported.

## Next optimization order

1. Split the setup measurement into binding, preference load/control, preference
   application, category/filter construction and splash teardown. Keep nested
   ADF reads exclusive so the new timings still reconcile.
2. Benchmark compressed prepared-record reads against the same uncompressed
   workload. The earlier host size probe is 109,102 versus 232,730 bytes, about
   53% fewer bytes. Fixed disk/seek costs and native decrunch/validation must be
   measured before predicting the startup saving. The 13.34 s bucket gives the
   largest observed area to investigate.
3. If applying sparse favourite overrides dominates setup, compare a bounded
   sparse application path with the current per-game hash lookups. Preserve
   exact identities, ON/OFF overrides, tombstones, collision behavior and the
   dense-set bound. Test a small fixture first, then the actual full count.
4. Review the 1.92 s cache-record validator after the larger buckets are resolved.
   Preserve bounded strings and scalar checks and the accepted source-ID policy.

The two seeks account for 2.74 s together. No new STEP interval, firmware or
hardware change is justified by this page. The next F10 counters page is needed
to assess request/window counts and retries/timeouts. No runtime, ADF, USB,
firmware, ROM, or release archive was changed while recording this result.
