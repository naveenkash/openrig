#!/usr/bin/env bash
# Validates the built plugins.
#   scripts/validate.sh [build-dir] [config]
# - VST3: pluginval at strictness 10
# - CLAP: clap-validator
# - AU (macOS): installs the component to ~/Library/Audio/Plug-Ins/Components
#   and runs auval, because auval only sees installed components.
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$ROOT/build}"
CONFIG="${2:-Debug}"
ART="$BUILD/src/OpenRig_artefacts/$CONFIG"
LOGS="$BUILD/validation"
mkdir -p "$LOGS"

CLAP_VALIDATOR_VERSION="0.4.1"
CLAP_VALIDATOR_BUILD="0.4.1-127-g152b982"

get_clap_validator() {
    local dest="$ROOT/tools/bin" asset bin
    case "$(uname -s)" in
        Darwin) asset="clap-validator-$CLAP_VALIDATOR_BUILD-macos-universal.zip" ;;
        Linux) asset="clap-validator-$CLAP_VALIDATOR_BUILD-ubuntu-22.04.zip" ;;
        *) asset="clap-validator-$CLAP_VALIDATOR_BUILD-windows.zip" ;;
    esac
    bin="$(find "$dest" -maxdepth 3 -type f \( -name clap-validator -o -name clap-validator.exe \) 2>/dev/null | head -1)"
    if [ -z "$bin" ]; then
        mkdir -p "$dest"
        local tmp; tmp="$(mktemp -d)"
        curl -fsSL -o "$tmp/cv.zip" "https://github.com/free-audio/clap-validator/releases/download/$CLAP_VALIDATOR_VERSION/$asset"
        "$ROOT/scripts/extract-zip.sh" "$tmp/cv.zip" "$dest/clap-validator"
        # Some archives contain a tarball.
        find "$dest/clap-validator" -name '*.tar.gz' -exec tar -xzf {} -C "$dest/clap-validator" \;
        rm -rf "$tmp"
        bin="$(find "$dest" -maxdepth 3 -type f \( -name clap-validator -o -name clap-validator.exe \) | head -1)"
        chmod +x "$bin"
    fi
    echo "$bin"
}

run_vst3() {
    local pv; pv="$("$ROOT/scripts/get-pluginval.sh")"
    local extra=()
    [ "${OPENRIG_SKIP_GUI_TESTS:-0}" = "1" ] && extra+=(--skip-gui-tests)
    "$pv" --strictness-level 10 --validate-in-process --timeout-ms 600000 ${extra[@]+"${extra[@]}"} \
        "$ART/VST3/OpenRig.vst3" > "$LOGS/vst3.log" 2>&1
}

run_clap() {
    local cv; cv="$(get_clap_validator)"
    "$cv" validate --only-failed "$ART/CLAP/OpenRig.clap" > "$LOGS/clap.log" 2>&1
}

run_au() {
    local comp="$HOME/Library/Audio/Plug-Ins/Components"
    mkdir -p "$comp"
    rm -rf "$comp/OpenRig.component"
    cp -R "$ART/AU/OpenRig.component" "$comp/"
    # Make the system re-scan components.
    killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true
    auval -strict -v aumf Orig Opnr > "$LOGS/au.log" 2>&1
}

status=0
run_vst3 & vst3_pid=$!
run_clap & clap_pid=$!
wait $vst3_pid; vst3=$?
wait $clap_pid; clap=$?

au=0
if [ "$(uname -s)" = "Darwin" ]; then
    run_au; au=$?
fi

report() {
    if [ "$2" -eq 0 ]; then echo "PASS  $1"; return; fi
    echo "FAIL  $1 (the end of $3:)"
    tail -40 "$3"
    status=1
}
report "VST3 pluginval strictness 10" $vst3 "$LOGS/vst3.log"
report "CLAP clap-validator" $clap "$LOGS/clap.log"
[ "$(uname -s)" = "Darwin" ] && report "AU auval" $au "$LOGS/au.log"
exit $status
