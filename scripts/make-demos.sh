#!/usr/bin/env bash
# Renders the demo clips in media/audio: factory presets played by the
# synthesised DI performances in tools/render/DemoDi.cpp.
# Usage: scripts/make-demos.sh [build-dir]
set -euo pipefail
BUILD_DIR="${1:-build}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RENDER="$BUILD_DIR/tools/render/openrig_render"
[ -x "$RENDER" ] || RENDER="$(find "$BUILD_DIR" -type f \( -name openrig_render -o -name openrig_render.exe \) | head -1)"
[ -n "$RENDER" ] && [ -x "$RENDER" ] || { echo "Build the openrig_render target first" >&2; exit 2; }

OUT="$ROOT/media/audio"
mkdir -p "$OUT"
for preset in glass-clean amber-crunch iron-rhythm molten-solo night-swells deep-pocket; do
  "$RENDER" --preset "factory/$preset" --demo auto --output "$OUT/$preset.ogg" | grep -v '^JUCE'
done
# The DI performances themselves, for comparison.
for style in clean rock lead bass; do
  "$RENDER" --preset factory/glass-clean --demo "$style" --save-di "$OUT/di-$style.ogg" \
    --output "${TMPDIR:-/tmp}/openrig-di-$style.wav" >/dev/null
done
ls -la "$OUT"
