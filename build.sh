#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
sdk="$(xcrun --sdk iphoneos --show-sdk-path)"
xcrun --sdk iphoneos clang -target arm64-apple-ios17.0 \
  -isysroot "$sdk" -fobjc-arc -fblocks -O2 -dynamiclib \
  YTMirror.m -framework Foundation -framework UIKit -framework QuartzCore -framework CoreGraphics \
  -Wl,-install_name,@rpath/YTMirror.dylib -o YTMirror.dylib
codesign --force --sign - YTMirror.dylib
codesign --verify YTMirror.dylib
