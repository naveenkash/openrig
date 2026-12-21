#!/usr/bin/env bash
# Renders the demo clips in media/audio: factory presets played by the dry
# guitar recordings beside them (di-*.flac, excerpts from Guitar-TECHS,
# CC BY 4.0; see THIRD_PARTY_NOTICES.md).
# Usage: scripts/make-demos.sh [build-dir]
set -euo pipefail
BUILD_DIR="${1:-build}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RENDER="$BUILD_DIR/tools/render/openrig_render"
[ -x "$RENDER" ] || RENDER="$(find "$BUILD_DIR" -type f \( -name openrig_render -o -name openrig_render.exe \) | head -1)"
[ -n "$RENDER" ] && [ -x "$RENDER" ] || { echo "Build the openrig_render target first" >&2; exit 2; }

OUT="$ROOT/media/audio"
for pair in glass-clean:clean amber-crunch:crunch iron-rhythm:riff molten-solo:lead night-swells:ambient; do
  preset="${pair%%:*}"
  di="${pair##*:}"
  "$RENDER" --preset "factory/$preset" --input "$OUT/di-$di.flac" --output "$OUT/$preset.ogg" | grep -v '^JUCE'
done
ls -la "$OUT"
