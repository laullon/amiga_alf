# ADR 0003 — Isolate a portable native protocol core

Date: 2026-12-08. Status: accepted for phase zero.

Begin native work with a small C99 payload codec independent of Amiga OS headers, allocation, graphics and floppy transport. Access multibyte wire fields byte by byte, never through packed host structs: the target 68000 is big endian and requires aligned accesses. Keep MFM decoding, CRC, DA head movement, deadlines and reboot outside this module.

Validate fixed byte vectors and deliberately unaligned input on the host. This establishes portable encoding/decoding behavior, not proof of m68k code generation, Kickstart compatibility or real floppy communication. The future target toolchain still must be pinned and exercised.
