#!/bin/sh
# Build the iOS simulator framework if needed and run the AU state restore checks.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

SIM_ID="${SIM_ID:-}"
if [ -z "$SIM_ID" ]; then
    SIM_ID="$(xcrun simctl list devices booted | awk -F '[()]' '/iPhone/ {print $2; exit}')"
fi
if [ -z "$SIM_ID" ]; then
    SIM_ID="$(xcrun simctl list devices available | awk -F '[()]' '/iPhone/ {print $2; exit}')"
fi
if [ -z "$SIM_ID" ]; then
    echo "No iPhone simulator is available"
    exit 1
fi

xcrun simctl boot "$SIM_ID" >/dev/null 2>&1 || true
xcrun simctl bootstatus "$SIM_ID" -b >/dev/null

DERIVED="${DERIVED:-$ROOT/build/ios-state-tests}"
xcodebuild \
    -project "$ROOT/DC9/AudioUnit/DC9.xcodeproj" \
    -scheme DC9Framework \
    -configuration Debug \
    -destination "id=$SIM_ID" \
    -derivedDataPath "$DERIVED" \
    build \
    CODE_SIGNING_ALLOWED=NO \
    CODE_SIGNING_REQUIRED=NO \
    CODE_SIGN_IDENTITY="" >/tmp/dc9_ios_state_build.log

FRAMEWORK_DIR="$DERIVED/Build/Products/Debug-iphonesimulator"
if [ ! -d "$FRAMEWORK_DIR/DC9Framework.framework" ]; then
    echo "DC9Framework.framework was not found in $FRAMEWORK_DIR"
    tail -n 40 /tmp/dc9_ios_state_build.log
    exit 1
fi

SDK="$(xcrun --sdk iphonesimulator --show-sdk-path)"
OUT="/tmp/dc9_au_state_restore_test"
xcrun --sdk iphonesimulator clang++ -std=c++17 -fobjc-arc -g \
    -target arm64-apple-ios15.0-simulator \
    -isysroot "$SDK" \
    -framework Foundation \
    -framework UIKit \
    -framework AudioToolbox \
    -framework AVFoundation \
    -framework CoreAudioKit \
    -F "$FRAMEWORK_DIR" \
    -framework DC9Framework \
    -I "$ROOT/DC9/AudioUnit/DC9Framework" \
    -Wl,-rpath,"$FRAMEWORK_DIR" \
    "$ROOT/tests/au_state_restore_test.mm" \
    -o "$OUT"

xcrun simctl spawn "$SIM_ID" "$OUT"
