#!/usr/bin/env bash
# Opens the real editor (web view, React UI, bridge) in the UI host app and
# runs its scripted round trip. Usage: scripts/ui-selftest.sh [build-dir] [config]
set -euo pipefail
BUILD_DIR="${1:-build}"
CONFIG="${2:-Debug}"
ART="$BUILD_DIR/tests/openrig_uihost_artefacts"
case "$(uname -s)" in
    Darwin) APP="$ART/$CONFIG/OpenRig UI Host.app/Contents/MacOS/OpenRig UI Host" ;;
    MINGW*|MSYS*|CYGWIN*) APP="$ART/$CONFIG/OpenRig UI Host.exe" ;;
    *) APP="$ART/$CONFIG/OpenRig UI Host" ;;
esac
[ -x "$APP" ] || APP="$(find "$ART" -type f \( -name 'OpenRig UI Host' -o -name 'OpenRig UI Host.exe' \) | head -1)"
if [ -z "$APP" ] || [ ! -f "$APP" ]; then
    echo "UI host not found under $ART (build the openrig_uihost target)" >&2
    exit 2
fi
# Its own settings file, so the run starts from defaults and leaves the
# user's preferences alone.
SETTINGS_DIR="$(mktemp -d)"
trap 'rm -rf "$SETTINGS_DIR"' EXIT
OUT="$(OPENRIG_SETTINGS_DIR="$SETTINGS_DIR" "$APP" 2>&1)" || { echo "$OUT"; echo "FAIL  UI self-test"; exit 1; }
echo "$OUT" | grep OPENRIG_UI_SELFTEST || echo "It quit before it finished: was its window closed?"
echo "$OUT" | grep -q "OPENRIG_UI_SELFTEST PASS" || { echo "FAIL  UI self-test"; exit 1; }
echo "PASS  UI self-test"
