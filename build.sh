#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

version="$(cat VERSION)"
if [[ ! "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[A-Za-z0-9]+([.-][A-Za-z0-9]+)*)?$ ]]; then
  echo "Invalid VERSION: $version" >&2
  exit 1
fi
output="YTMirror_${version}.dylib"
sdk="$(xcrun --sdk iphoneos --show-sdk-path)"
xcrun --sdk iphoneos clang -target arm64-apple-ios17.0 \
  -isysroot "$sdk" -fobjc-arc -fblocks -O2 -dynamiclib \
  YTMirror.m -framework Foundation -framework UIKit -framework QuartzCore -framework CoreGraphics \
  -Wl,-install_name,@rpath/YTMirror.dylib -o "$output"
codesign --force --sign - "$output"
codesign --verify "$output"
printf 'Built %s\n' "$output"
