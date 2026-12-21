#!/usr/bin/env bash
# Builds the Linux release: a tarball with the plug-ins, the standalone app
# and an install script.
# Usage: packaging/linux/make-tarball.sh [build-dir] [config] [out-dir]
set -euo pipefail

BUILD_DIR="${1:-build}"
CONFIG="${2:-Release}"
OUT_DIR="${3:-dist}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ART="$BUILD_DIR/src/OpenRig_artefacts/$CONFIG"
VERSION="$(sed -n 's/^project(OpenRig VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
ARCH="$(uname -m)"
NAME="OpenRig-$VERSION-Linux-$ARCH"

[ -d "$ART/VST3/OpenRig.vst3" ] || { echo "No $CONFIG build in $ART" >&2; exit 2; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
DIR="$WORK/$NAME"
mkdir -p "$DIR" "$OUT_DIR"

cp -R "$ART/VST3/OpenRig.vst3" "$DIR/"
[ -f "$ART/CLAP/OpenRig.clap" ] && cp "$ART/CLAP/OpenRig.clap" "$DIR/"
[ -f "$ART/Standalone/OpenRig" ] && cp "$ART/Standalone/OpenRig" "$DIR/"
cp "$ROOT/packaging/linux/install.sh" "$ROOT/packaging/linux/openrig.desktop" "$DIR/"
cp "$ROOT/packaging/icon/openrig-256.png" "$DIR/openrig.png"
cp "$ROOT/LICENSE" "$ROOT/THIRD_PARTY_NOTICES.md" "$DIR/"
chmod +x "$DIR/install.sh"

OUT="$OUT_DIR/$NAME.tar.gz"
tar -C "$WORK" -czf "$OUT" "$NAME"
echo "$OUT"
