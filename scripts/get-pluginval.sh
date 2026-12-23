#!/usr/bin/env bash
# Downloads a pinned pluginval release into tools/bin (not committed).
set -euo pipefail

VERSION="v1.0.4"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/tools/bin"
mkdir -p "$DEST"

case "$(uname -s)" in
    Darwin) ASSET="pluginval_macOS.zip"; BIN="$DEST/pluginval.app/Contents/MacOS/pluginval" ;;
    Linux) ASSET="pluginval_Linux.zip"; BIN="$DEST/pluginval" ;;
    MINGW*|MSYS*|CYGWIN*) ASSET="pluginval_Windows.zip"; BIN="$DEST/pluginval.exe" ;;
    *) echo "unsupported OS" >&2; exit 1 ;;
esac

if [ ! -x "$BIN" ]; then
    TMP="$(mktemp -d)"
    curl -fsSL -o "$TMP/pluginval.zip" "https://github.com/Tracktion/pluginval/releases/download/$VERSION/$ASSET"
    "$ROOT/scripts/extract-zip.sh" "$TMP/pluginval.zip" "$DEST"
    rm -rf "$TMP"
    chmod +x "$BIN"
fi
echo "$BIN"
