#!/usr/bin/env bash
# Formats every source file.  scripts/format.sh [--check]
# CLANG_FORMAT picks the program; versions 21 agree with each other.
set -euo pipefail
cd "$(dirname "$0")/.."
CF="${CLANG_FORMAT:-$(command -v clang-format || xcrun -f clang-format)}"
if [ "${1:-}" = "--check" ]; then
  CPP=(--dry-run -Werror) TS=--check
else
  CPP=(-i) TS=--write
fi
git ls-files -z --cached --others --exclude-standard 'src/*.cpp' 'src/*.h' 'tests/*.cpp' 'tests/*.h' 'bench/*.cpp' 'bench/*.h' 'tools/*.cpp' 'tools/*.h' |
  while IFS= read -r -d '' f; do [ -f "$f" ] && printf '%s\0' "$f"; done | xargs -0 "$CF" "${CPP[@]}"
npx --no-install prettier "$TS" --log-level warn src site scripts
