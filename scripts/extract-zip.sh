#!/usr/bin/env bash
# Unpacks a zip:  scripts/extract-zip.sh <file.zip> <folder>
# GitHub's Windows machines have no unzip, but Windows' own tar reads zips.
set -euo pipefail
mkdir -p "$2"
if command -v unzip >/dev/null; then
    unzip -q -o "$1" -d "$2"
else
    /c/Windows/System32/tar.exe -xf "$1" -C "$2"
fi
