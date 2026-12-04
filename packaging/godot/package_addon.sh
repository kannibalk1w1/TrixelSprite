#!/bin/sh
# Zip of the Godot addon, in the layout that the Godot Asset Library and
# the AssetLib installer expect: addons/trisprite/... at the top.
# Usage: package_addon.sh [version] [output dir]
set -eu
VERSION="${1:-dev}"
OUT="${2:-.}"
root=$(cd "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
mkdir -p "$tmp/addons"
cp -r "$root/godot/addons/trisprite" "$tmp/addons/"
# Godot makes the .import files again when it imports the addon.
find "$tmp/addons" -name "*.import" -delete
zip_name="trisprite-godot-addon-$VERSION.zip"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
rm -f "$OUT/$zip_name"
(cd "$tmp" && zip -q -r -X "$OUT/$zip_name" addons)
rm -rf "$tmp"
echo "$OUT/$zip_name"
