#!/usr/bin/env bash
# Installs the latest OpenRig release on macOS or Linux:
#   curl -fsSL https://naveenkash.github.io/openrig/install.sh | bash
# macOS: runs the release's .pkg (asks for your password).
# Linux: runs the release's own install.sh; options go through to it, e.g.
#   curl -fsSL https://naveenkash.github.io/openrig/install.sh | sudo bash -s -- --system
set -euo pipefail

RELEASES="https://github.com/naveenkash/openrig/releases"

# In a function, so a download cut short runs nothing.
main() {
  local system version file
  system="$(uname -s)"
  version="$(curl -fsSL -o /dev/null -w '%{url_effective}' "$RELEASES/latest")"
  version="${version##*/v}"
  case "$system" in
    Darwin) file="OpenRig-$version-macOS.pkg" ;;
    Linux)
      [ "$(uname -m)" = x86_64 ] || { echo "OpenRig for Linux is x86-64 only; this is $(uname -m)." >&2; exit 1; }
      file="OpenRig-$version-Linux-x86_64.tar.gz"
      ;;
    *) echo "This script installs on macOS and Linux. For Windows: $RELEASES/latest" >&2; exit 1 ;;
  esac

  # Not local: the trap runs after main has returned.
  work="$(mktemp -d)"
  trap 'rm -rf "$work"' EXIT
  echo "Downloading OpenRig $version..."
  curl -fL --progress-bar -o "$work/$file" "$RELEASES/download/v$version/$file"

  if [ "$system" = Darwin ]; then
    echo "Installing the app and the VST3, AU and CLAP plug-ins (needs your password)..."
    sudo installer -pkg "$work/$file" -target /
    echo "Done. Rescan plug-ins in your DAW if OpenRig doesn't appear."
  else
    tar -xzf "$work/$file" -C "$work"
    "$work/${file%.tar.gz}/install.sh" "$@"
  fi
}

main "$@"
