#!/usr/bin/env bash
# After a release is published: points the Homebrew cask at it.
#   scripts/update-cask.sh          the version in CMakeLists.txt
#   scripts/update-cask.sh 1.0.4    that release
# Reads the macOS installer's hash from the GitHub release and pushes the
# cask's new version and hash to naveenkash/homebrew-tap.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
version="${1:-$(sed -n 's/^project(OpenRig VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")}"
installer="OpenRig-$version-macOS.pkg"

hash="$(gh release view "v$version" --repo naveenkash/openrig --json assets \
  --jq ".assets[] | select(.name == \"$installer\") | .digest")"
hash="${hash#sha256:}"
[ "${#hash}" = 64 ] || { echo "Release v$version has no $installer." >&2; exit 1; }

tap="$(mktemp -d)"
trap 'rm -rf "$tap"' EXIT
git clone --quiet https://github.com/naveenkash/homebrew-tap "$tap"
cask="$tap/Casks/openrig.rb"
sed -i.bak -E "s/^  version \".*\"/  version \"$version\"/; s/^  sha256 \".*\"/  sha256 \"$hash\"/" "$cask"
rm "$cask.bak"

if git -C "$tap" diff --quiet; then
  echo "The cask is already at $version."
  exit 0
fi
git -C "$tap" -c user.name=naveenkash commit --quiet --all --message "openrig $version"
git -C "$tap" push --quiet
echo "The cask is now at $version."
