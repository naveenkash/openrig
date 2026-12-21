#!/usr/bin/env bash
# Runs the CPU benchmark (PRD N3).  scripts/bench.sh [build-dir] [config] [seconds]
# Use an optimised build: Debug numbers are meaningless.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$ROOT/build-release}"
SECONDS_OF_AUDIO="${3:-10}"
cmake --build "$BUILD" --target openrig_bench >/dev/null
BIN="$(find "$BUILD/bench" -maxdepth 3 -type f \( -name openrig_bench -o -name openrig_bench.exe \) | head -1)"
"$BIN" "$SECONDS_OF_AUDIO"
