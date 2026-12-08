#!/bin/sh
# Project-local, pinned compiler installation; no system package changes.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "$(uname -s)/$(uname -m)" != "Darwin/arm64" ]; then
    echo 'This pinned download is for macOS arm64. Set ALF_TOOLCHAIN to a compatible installation instead.' >&2
    exit 1
fi
DEST="$ROOT/.local/toolchain"
ARCHIVE="$DEST/compiler.tar.xz"
DIGEST=52e26c1d5162cc98557c93888742e828656258633d58d165dae357a88e204577
URL=https://github.com/AmigaPorts/m68k-amigaos-gcc/releases/download/v16.2-rc27/m68k-amigaos-gcc-16.2-rc27-arm64-darwin.tar.xz
mkdir -p "$DEST"
if [ ! -f "$ARCHIVE" ]; then
    curl -fL "$URL" -o "$ARCHIVE.download"
    mv "$ARCHIVE.download" "$ARCHIVE"
fi
ACTUAL=$(shasum -a 256 "$ARCHIVE")
ACTUAL=${ACTUAL%% *}
if [ "$ACTUAL" != "$DIGEST" ]; then
    echo 'Compiler archive checksum mismatch; refusing to extract.' >&2
    exit 1
fi
tar -xf "$ARCHIVE" -C "$DEST"
"$DEST/m68k-amigaos-gcc-16.2/bin/m68k-amigaos-gcc" --version
