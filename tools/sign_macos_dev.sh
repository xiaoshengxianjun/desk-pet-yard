#!/bin/sh
# Sign the deployed frameworks and plugins before their containing application.
set -eu
app=${1:?Usage: sh tools/sign_macos_dev.sh path/to/DeskPetYard.app}
project=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
find "$app/Contents/PlugIns" -type f -name '*.dylib' -exec codesign --force --sign - {} \;
for framework in "$app"/Contents/Frameworks/*.framework; do
    codesign --force --sign - "$framework"
done
codesign --force --sign - --entitlements "$project/packaging/macos/DeskPetYard.entitlements" "$app"
codesign --verify --deep --strict "$app"
