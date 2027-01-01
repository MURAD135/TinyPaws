#!/bin/bash
# Local source build for an Apple Mac. Does not install dependencies or change trust settings.
set -eu
umask 077
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
cd "$(dirname "$0")"
project="$(cd .. && pwd -P)"
cd "$project"
test "$(uname -s)" = Darwin || { echo 'This build requires macOS.' >&2; exit 2; }
if ! xcode-select -p >/dev/null 2>&1; then
  echo 'Install Apple Command Line Tools or Xcode before building.' >&2
  exit 3
fi
if test -f MAC-SHA256SUMS.txt; then
  shasum -a 256 -c MAC-SHA256SUMS.txt
fi
plutil -lint macos/Info.plist
for lang in en ar; do plutil -lint "macos/Resources/$lang.lproj/Localizable.strings"; done
test "$(find macos/Resources -type f -name 'p*-*.png' | wc -l | tr -d ' ')" = 145
test "$(find macos/Resources -type f -name 'toy*.png' | wc -l | tr -d ' ')" = 5
test -f macos/Resources/Menu.png
test -f macos/TinyPaws.mm
mkdir -p "$project/build-mac"
out="$(mktemp -d "$project/build-mac/preview.XXXXXXXX")"
printf 'Output: %s\n' "$out"
sdk="$(xcrun --sdk macosx --show-sdk-path)"
# Run the shared tests on this machine's native architecture.
xcrun --sdk macosx clang++ -std=c++20 -Wall -Wextra -O2 -isysroot "$sdk" \
  -Isrc -Itests -Imacos macos/SharedTests.cpp -o "$out/SharedTests"
"$out/SharedTests"
app="$out/TinyPaws.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp macos/Info.plist "$app/Contents/Info.plist"
cp macos/Resources/*.png "$app/Contents/Resources/"
for lang in en ar; do
  mkdir "$app/Contents/Resources/$lang.lproj"
  cp "macos/Resources/$lang.lproj/Localizable.strings" "$app/Contents/Resources/$lang.lproj/"
done
iconutil -c icns macos/Icon.iconset -o "$app/Contents/Resources/TinyPaws.icns"
xcrun --sdk macosx clang++ -std=c++20 -Wall -Wextra -O2 -fobjc-arc -fblocks -isysroot "$sdk" \
  -mmacosx-version-min=12.0 -arch arm64 -arch x86_64 -framework AppKit -framework Foundation \
  -Isrc -Imacos macos/TinyPaws.mm -o "$app/Contents/MacOS/TinyPaws"
xcrun lipo "$app/Contents/MacOS/TinyPaws" -verify_arch arm64 x86_64
xcrun lipo -info "$app/Contents/MacOS/TinyPaws"
# Local-only ad-hoc signature. No identity, certificate import, keychain modification or notarization.
codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict --verbose=2 "$app"
"$app/Contents/MacOS/TinyPaws" --check-bundle
archive="$out/TinyPaws-macOS-0.5.0-alpha.1-local.zip"
ditto -c -k --keepParent "$app" "$archive"
mkdir "$out/verify"
ditto -x -k "$archive" "$out/verify"
cmp "$app/Contents/MacOS/TinyPaws" "$out/verify/TinyPaws.app/Contents/MacOS/TinyPaws"
codesign --verify --strict --verbose=2 "$out/verify/TinyPaws.app"
"$out/verify/TinyPaws.app/Contents/MacOS/TinyPaws" --check-bundle
(cd "$out" && shasum -a 256 TinyPaws.app/Contents/MacOS/TinyPaws TinyPaws-macOS-0.5.0-alpha.1-local.zip > SHA256SUMS.txt)
printf '\nBuilt the local preview at %s\n' "$app"
if test -t 1; then open -R "$app"; fi
