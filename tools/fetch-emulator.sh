#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
version=0.5.1
archive=fm1-emu-${version}-linux-x86_64.tar.gz
checksum=2b4b5cc89bc42edc91dc64830b912633bde35b5fb8a66c173341ed9a851917b7
if [ "$(uname -s)-$(uname -m)" != Linux-x86_64 ]; then
    echo "This downloader is for Linux x86-64. Other builds are on the fm1-emu GitHub releases page." >&2
    exit 1
fi
mkdir -p emulator
cd emulator
if [ ! -f "$archive" ]; then
    curl --fail --location --output "$archive.part" \
        "https://github.com/joakimeriksson/fm1-emu/releases/download/v${version}/${archive}"
    mv "$archive.part" "$archive"
fi
printf '%s  %s\n' "$checksum" "$archive" | sha256sum --check
tar -xzf "$archive"
