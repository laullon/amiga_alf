# Licensing and provenance

## A.L.F. license

Copyright (C) 2026 German Laullon and A.L.F. contributors.

Except for material carrying separate notices below, A.L.F.'s original source code, tools and documentation are licensed under the **GNU General Public License, version 3 only**. The SPDX identifier is `GPL-3.0-only`. The complete, unmodified license is in [LICENSE](../LICENSE).

A.L.F. is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 3.

A.L.F. is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

GPLv3 permits commercial use and distribution. Distribution of covered binaries must include or offer the corresponding source in a manner permitted by the license. Modified covered versions must remain under GPLv3, with notices preserved. Private use does not require publishing changes. The [official GPLv3 text](https://www.gnu.org/licenses/gpl-3.0.html) defines the terms; this summary does not add restrictions.

This license was selected so improvements distributed as part of A.L.F. remain available to users and other developers. It does not impose a noncommercial restriction.

## Bootloader

`amiga/boot/bootblock.S` is derived from the selector's `amiga/adf/bootblock.S`, written by Keir Fraser and released under the Unlicense. The file's existing public-domain/Unlicense notice and [COPYING](../amiga/boot/COPYING) remain in place, including for A.L.F.'s changes to this file. The root GPL notice does not replace those terms.

A.L.F.'s changes remove the DOS fallback, add allocation and read-failure handling, and reserve a bounded hunk table. The image packer and native UI are separately written A.L.F. code.

## FlashFloppy and reference sources

FlashFloppy has its own public-domain/Unlicense terms with explicit FATFS and USB exceptions. The A.L.F. Load Startup firmware patch is available under GPLv3 or, at your option, the Unlicense in [firmware/COPYING](../firmware/COPYING). This additional permission keeps the patch compatible with upstream firmware and its STM32-only USB component conditions. It does not relicense upstream FlashFloppy or its dependencies. Preserve the upstream notices and include their applicable terms with any firmware distribution, along with source and notices for the A.L.F. patch contributions.

The reference selector README identifies GPLv3, while individual files may carry GPLv2-or-later or other notices. The ignored upstream checkouts are research references, not a blanket grant to copy every file under A.L.F.'s license. Review each file's notices before incorporating additional upstream code.

## Compiler and external content

Compiler-provided Amiga headers are not vendored. Compiler runtime arithmetic helpers are linked into local output through `-lgcc`; retain the applicable runtime license and exception notices when packaging binaries. A.L.F.'s license choice does not replace the required provenance review for a release.

No compiler archive, Kickstart ROM, ROM key, game image, scraped artwork or upstream firmware binary is committed here. Those materials remain subject to their own rights and permissions. Owning a copy of A.L.F. does not grant rights to redistribute them.

## Binary release checklist

- Include the GPLv3 license and A.L.F. copyright notice.
- Supply the exact corresponding A.L.F. source and build instructions for the binary, including local release changes.
- Preserve the bootloader's Unlicense notice and all applicable firmware/dependency notices.
- Include the applicable compiler runtime license and exception information.
- Keep ROMs and private library content out of release archives. Include third-party games only with documented redistribution permission and their notices.

The [first-tester guide](first-test-guide.md) describes the current source-build workflow. A public binary package still needs its own complete source and notices bundle.
