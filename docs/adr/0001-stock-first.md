# ADR 0001 — Stock integration first

Date: 2026-12-08. Status: accepted for phase zero.

The earlier architecture assumed a FlashFloppy fork and custom metadata RPC. Source inspection confirms stock sector access and slot selection. Explore these before introducing a fork. Keep firmware integration isolated and pin reference revisions. A fork remains possible if session management or measured transfer performance requires it.

Consequence: fewer moving parts initially; host FAT handling and safe slot configuration still need investigation. Reset detection remains a gate, never inferred from startup-image behavior.
