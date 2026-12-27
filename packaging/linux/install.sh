#!/usr/bin/env bash
# Installs OpenRig from this folder.
#   ./install.sh               for you only: ~/.vst3, ~/.clap, ~/.local
#   sudo ./install.sh --system for everyone: /usr/local/lib/vst3, /usr/local/lib/clap, /usr/local
#   ./install.sh --uninstall   (add --system to remove a system install)
# Needs Ubuntu 24.04, Debian 13 or another Linux with glibc 2.38 or newer, and
# GTK 3, WebKitGTK 4.1 and ALSA: sudo apt install libgtk-3-0t64 libwebkit2gtk-4.1-0 libasound2t64
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
SYSTEM=0
UNINSTALL=0
for arg in "$@"; do
  case "$arg" in
    --system) SYSTEM=1 ;;
    --uninstall) UNINSTALL=1 ;;
    -h|--help) sed -n '2,7p' "$0"; exit 0 ;;
    *) echo "Unknown option: $arg" >&2; exit 2 ;;
  esac
done

if [ "$SYSTEM" = 1 ]; then
  VST3="/usr/local/lib/vst3"
  CLAP="/usr/local/lib/clap"
  BIN="/usr/local/bin"
  SHARE="/usr/local/share"
else
  VST3="$HOME/.vst3"
  CLAP="$HOME/.clap"
  BIN="$HOME/.local/bin"
  SHARE="$HOME/.local/share"
fi
APPS="$SHARE/applications"
ICONS="$SHARE/icons/hicolor/256x256/apps"

if [ "$UNINSTALL" = 1 ]; then
  rm -rf "$VST3/OpenRig.vst3"
  rm -f "$CLAP/OpenRig.clap" "$BIN/OpenRig" "$APPS/openrig.desktop" "$ICONS/openrig.png"
  echo "OpenRig removed. Your presets in ~/Documents/OpenRig are kept."
  exit 0
fi

mkdir -p "$VST3" "$CLAP" "$BIN" "$APPS" "$ICONS"
rm -rf "$VST3/OpenRig.vst3"
cp -R "$HERE/OpenRig.vst3" "$VST3/"
echo "VST3        $VST3/OpenRig.vst3"
if [ -f "$HERE/OpenRig.clap" ]; then
  cp "$HERE/OpenRig.clap" "$CLAP/"
  echo "CLAP        $CLAP/OpenRig.clap"
fi
if [ -f "$HERE/OpenRig" ]; then
  install -m 755 "$HERE/OpenRig" "$BIN/OpenRig"
  install -m 644 "$HERE/openrig.png" "$ICONS/openrig.png"
  sed "s|^Exec=.*|Exec=$BIN/OpenRig|" "$HERE/openrig.desktop" >"$APPS/openrig.desktop"
  echo "Standalone  $BIN/OpenRig (and in your applications menu)"
fi

missing=""
if command -v ldconfig >/dev/null 2>&1; then
  libs="$(ldconfig -p 2>/dev/null || true)"
  for lib in libwebkit2gtk-4.1.so libgtk-3.so libasound.so; do
    grep -q "$lib" <<<"$libs" || missing="$missing $lib"
  done
fi
if [ -n "$missing" ]; then
  echo
  echo "Missing libraries:$missing"
  echo "On Debian/Ubuntu: sudo apt install libgtk-3-0t64 libwebkit2gtk-4.1-0 libasound2t64"
fi
echo
echo "Done. Rescan plug-ins in your DAW if OpenRig doesn't appear."
