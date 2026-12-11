# ADR 0017 — Offline genre enrichment with metadata-only repacking

Status: implemented and host-tested. Date: 2026-12-11.

The user reported roughly 30-second full-library loading and requested actual
categories. The existing imported manifest had no genre metadata. Enrich full
titles from local bulk genre facts; retain the future scraper as separate work.
Use source priorities and release years, keep ambiguous/unmatched entries in
OTHER and retain a private review report. Publish source provenance rather than
the full external databases or private collection.

Add a Python-only metadata repacker. Validate the existing source and all ordered
launch identities before preserving its disk fingerprints and replacing genre,
year and default-favourite fields. Changes to game-image bytes still require the
ordinary fingerprinting generator. Prefill the same universal ADF from the new
catalog, using the current tested image as input so user preference pages survive.
No native code, firmware, record size or catalog/cache format change is needed.

Record the approximate hardware baseline and an offline prepared-cache compression
size experiment. Full timing counters and native decompression benchmarks are the
next evidence gate for that separate optimization. See the
[genre guide and source evidence](../catalog-genres.md).
