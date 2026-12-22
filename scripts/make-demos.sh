#!/usr/bin/env bash
# Makes the demo clips the landing page plays and the README links to: each
# preset played by one of the dry guitar recordings in media/audio (excerpts
# from Guitar-TECHS, CC BY 4.0; see THIRD_PARTY_NOTICES.md), beside that
# recording on its own. All are brought to one loudness, so that switching
# between them compares the sound and not the volume.
# The waveforms on the page are in site/src/data/peaks.json, not made here.
# Needs ffmpeg.  scripts/make-demos.sh [build-dir] [out-dir]
set -euo pipefail
cd "$(dirname "$0")/.."
BUILD_DIR="${1:-build}"
OUT="${2:-site/public/audio}"
RENDER="$(find "$BUILD_DIR" -type f \( -name openrig_render -o -name openrig_render.exe \) | head -1)"
[ -n "$RENDER" ] || { echo "Build the openrig_render target first" >&2; exit 2; }
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$OUT"

# encode <in> <out.mp3> <channels> <kbit/s>
encode() {
  local loudness
  loudness="$(ffmpeg -hide_banner -nostats -i "$1" -af ebur128 -f null - 2>&1 | awk '$1 == "I:" { i = $2 } END { print i }')"
  ffmpeg -v error -y -i "$1" -af "volume=$(awk "BEGIN { print -20 - ($loudness) }")dB,apad=whole_dur=18" -t 18 -ar 48000 -ac "$3" -b:a "$4k" "$2"
}

for pair in amber-crunch:crunch tape-slap:crunch velvet-tremolo:clean sunday-rotary:clean \
  jet-stream:crunch black-iron:riff last-encore:lead northern-lights:ambient; do
  name="${pair%%:*}"
  dry="media/audio/di-${pair##*:}.flac"
  preset="site/public/presets/$name.openrig"
  [ -f "$preset" ] || preset="factory/$name"
  "$RENDER" --preset "$preset" --input "$dry" --output "$TMP/$name.wav" | grep -v '^JUCE'
  encode "$TMP/$name.wav" "$OUT/$name-rig.mp3" 2 160
  encode "$dry" "$OUT/$name-dry.mp3" 1 112
done
