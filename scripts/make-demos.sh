#!/usr/bin/env bash
# Makes the demo clips the landing page plays and the README links to: each
# preset played by one of the dry guitar recordings in media/audio (excerpts
# from Guitar-TECHS, CC BY 4.0; see THIRD_PARTY_NOTICES.md), beside that
# recording on its own. All are brought to one loudness, so that switching
# between them compares the sound and not the volume.
# Also writes the waveforms the page draws, site/src/data/peaks.json.
# Needs ffmpeg and node.  scripts/make-demos.sh [build-dir]
set -euo pipefail
cd "$(dirname "$0")/.."
BUILD_DIR="${1:-build}"
OUT="site/public/audio"
RENDER="$(find "$BUILD_DIR" -type f \( -name openrig_render -o -name openrig_render.exe \) | head -1)"
[ -n "$RENDER" ] || { echo "Build the openrig_render target first" >&2; exit 2; }
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# encode <in> <out.mp3> <channels> <kbit/s>
encode() {
  local loudness
  loudness="$(ffmpeg -hide_banner -nostats -i "$1" -af ebur128 -f null - 2>&1 | awk '$1 == "I:" { i = $2 } END { print i }')"
  ffmpeg -v error -y -i "$1" -af "volume=$(awk "BEGIN { print -20 - ($loudness) }")dB,apad=whole_dur=18" -t 18 -ar 48000 -ac "$3" -b:a "$4k" "$2"
}

names=()
for pair in amber-crunch:crunch tape-slap:crunch velvet-tremolo:clean sunday-rotary:clean \
  jet-stream:crunch black-iron:riff last-encore:lead northern-lights:ambient; do
  name="${pair%%:*}"
  dry="media/audio/di-${pair##*:}.flac"
  preset="site/public/presets/$name.openrig"
  [ -f "$preset" ] || preset="factory/$name"
  "$RENDER" --preset "$preset" --input "$dry" --output "$TMP/$name.wav" | grep -v '^JUCE'
  encode "$TMP/$name.wav" "$OUT/$name-rig.mp3" 2 160
  encode "$dry" "$OUT/$name-dry.mp3" 1 112
  for side in rig dry; do
    ffmpeg -v error -i "$OUT/$name-$side.mp3" -ac 1 -ar 8000 -f f32le "$TMP/$name-$side.f32"
  done
  names+=("$name")
done

# 180 bars for each clip: the loudest sample in each tenth of a second.
node -e '
  const { readFileSync, writeFileSync } = require("fs");
  const [dir, ...names] = process.argv.slice(1);
  const bars = (file) => {
    const bytes = readFileSync(file);
    const samples = new Float32Array(bytes.buffer, bytes.byteOffset, bytes.length / 4);
    const width = Math.floor(samples.length / 180);
    return Array.from({ length: 180 }, (_, i) => {
      const loudest = samples.subarray(i * width, (i + 1) * width).reduce((m, x) => Math.max(m, Math.abs(x)), 0);
      return Number(loudest.toFixed(2));
    });
  };
  const peaks = names.map((n) => [n, { rig: bars(`${dir}/${n}-rig.f32`), dry: bars(`${dir}/${n}-dry.f32`) }]);
  writeFileSync("site/src/data/peaks.json", JSON.stringify(Object.fromEntries(peaks)));
' "$TMP" "${names[@]}"
