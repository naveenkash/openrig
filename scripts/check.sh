#!/usr/bin/env bash
# Everything that can be checked without building the C++: seconds, not
# minutes, so run it after every change. CI runs it too.
set -uo pipefail
cd "$(dirname "$0")/.."
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
run() {
  local name="$1"
  shift
  ("$@" >"$OUT/$name.log" 2>&1 && touch "$OUT/$name.ok") &
}
run format scripts/format.sh --check
run structure node scripts/check-structure.mjs
run lint npx --no-install oxlint --deny-warnings
run types npm run typecheck
run tests npm test
wait
failed=0
for name in format structure lint types tests; do
  if [ -f "$OUT/$name.ok" ]; then
    echo "PASS  $name"
    grep '^Structure:' "$OUT/$name.log" || true
  else
    echo "FAIL  $name"
    cat "$OUT/$name.log"
    failed=1
  fi
done
exit $failed
