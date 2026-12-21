#!/usr/bin/env bash
# Builds the macOS installer: one .pkg with a choice for each format, shown
# as a list of tick boxes (customize="always"), not behind a Customize button.
#   VST3        -> /Library/Audio/Plug-Ins/VST3
#   AU          -> /Library/Audio/Plug-Ins/Components
#   CLAP        -> /Library/Audio/Plug-Ins/CLAP
#   Standalone  -> /Applications
#
# Usage: packaging/macos/make-pkg.sh [build-dir] [config] [out-dir]
# The package is unsigned (see README: "Installing on macOS"). Set
# OPENRIG_SIGN_IDENTITY to a "Developer ID Installer" identity to sign it.
set -euo pipefail

BUILD_DIR="${1:-build}"
CONFIG="${2:-Release}"
OUT_DIR="${3:-dist}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ART="$BUILD_DIR/src/OpenRig_artefacts/$CONFIG"
VERSION="$(sed -n 's/^project(OpenRig VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
ID="org.openrig"

[ -d "$ART/VST3/OpenRig.vst3" ] || { echo "No $CONFIG build in $ART" >&2; exit 2; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$OUT_DIR" "$WORK/pkgs" "$WORK/resources"

# Dragging the app to the Bin leaves the plug-ins behind, so the package
# also installs a small app that removes all of it.
UNINSTALLER="$WORK/uninstaller/Uninstall OpenRig.app"
mkdir -p "$WORK/uninstaller"
osacompile -o "$UNINSTALLER" "$ROOT/packaging/macos/uninstall.applescript"

# name, bundle, install location, package id
components=(
  "Standalone|$ART/Standalone/OpenRig.app|/Applications|$ID.app"
  "VST3|$ART/VST3/OpenRig.vst3|/Library/Audio/Plug-Ins/VST3|$ID.vst3"
  "AU|$ART/AU/OpenRig.component|/Library/Audio/Plug-Ins/Components|$ID.au"
  "CLAP|$ART/CLAP/OpenRig.clap|/Library/Audio/Plug-Ins/CLAP|$ID.clap"
  "Uninstaller|$UNINSTALLER|/Applications|$ID.uninstaller"
)

choices=""
outline=""
for entry in "${components[@]}"; do
  IFS='|' read -r name bundle location pkgid <<<"$entry"
  if [ ! -d "$bundle" ]; then
    echo "skipping $name: $bundle not built" >&2
    continue
  fi
  stage="$WORK/root-$name"
  mkdir -p "$stage"
  cp -R "$bundle" "$stage/"
  # Every binary must carry at least an ad-hoc signature to load on Apple
  # Silicon; re-sign in case anything in the bundle changed after linking.
  codesign --force --deep --sign "${OPENRIG_CODESIGN_IDENTITY:--}" "$stage/$(basename "$bundle")"
  # Install exactly where we say: never "relocate" onto an older copy the
  # user moved elsewhere.
  pkgbuild --analyze --root "$stage" "$WORK/$name.plist" >/dev/null
  plutil -replace BundleIsRelocatable -bool NO "$WORK/$name.plist"
  # Always install what the user chose, even over a copy with a higher
  # version number: otherwise the installer skips it without a word.
  plutil -replace BundleIsVersionChecked -bool NO "$WORK/$name.plist"
  pkgbuild --quiet --root "$stage" --component-plist "$WORK/$name.plist" \
    --identifier "$pkgid" --version "$VERSION" --install-location "$location" \
    "$WORK/pkgs/$name.pkg"
  title="$name"
  case "$name" in
    VST3) title="VST3 Plug-In"; description="For most DAWs." ;;
    AU) title="Audio Unit (AU)"; description="For Logic Pro, GarageBand and other AU hosts." ;;
    CLAP) title="CLAP Plug-In"; description="For hosts that support CLAP." ;;
    Standalone) title="Standalone App"; description="Play without a DAW: OpenRig in Applications." ;;
    Uninstaller) title="Uninstaller"; description="Uninstall OpenRig, in Applications: removes the app and every plug-in in one step." ;;
  esac
  choices+="  <choice id=\"$pkgid\" title=\"$title\" description=\"$description\"><pkg-ref id=\"$pkgid\"/></choice>
  <pkg-ref id=\"$pkgid\" version=\"$VERSION\" onConclusion=\"none\">$name.pkg</pkg-ref>
"
  outline+="    <line choice=\"$pkgid\"/>
"
done

{ cat "$ROOT/LICENSE"; printf '\n\n'; cat "$ROOT/THIRD_PARTY_NOTICES.md"; } >"$WORK/resources/LICENSE.txt"
cat >"$WORK/resources/welcome.html" <<EOF
<html><body style="font-family: -apple-system, sans-serif; font-size: 13px">
<h2>OpenRig $VERSION</h2>
<p>A free, open-source guitar and bass amp and effects rig.</p>
<p>This installs the VST3, AU and CLAP plug-ins for all users, and the standalone app in Applications.
The next steps list each part with a tick box, so you can leave out any you don't need.</p>
<p>After installing, rescan plug-ins in your DAW if OpenRig doesn't appear.</p>
<p>To remove OpenRig later, open <b>Uninstall OpenRig</b> in Applications. Moving the app to the Bin does not remove the plug-ins.</p>
</body></html>
EOF

cat >"$WORK/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>OpenRig $VERSION</title>
  <welcome file="welcome.html" mime-type="text/html"/>
  <license file="LICENSE.txt" mime-type="text/plain"/>
  <options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_localSystem="true"/>
  <volume-check><allowed-os-versions><os-version min="12.0"/></allowed-os-versions></volume-check>
  <choices-outline>
$outline  </choices-outline>
$choices</installer-gui-script>
EOF

OUT="$OUT_DIR/OpenRig-$VERSION-macOS.pkg"
sign=()
[ -n "${OPENRIG_SIGN_IDENTITY:-}" ] && sign=(--sign "$OPENRIG_SIGN_IDENTITY")
productbuild --quiet --distribution "$WORK/distribution.xml" --resources "$WORK/resources" \
  --package-path "$WORK/pkgs" ${sign[@]+"${sign[@]}"} "$OUT"
echo "$OUT"
