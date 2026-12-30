#!/usr/bin/env bash
# Builds the iPhone and iPad app on a Mac: dist/ToToYo-ios.ipa
#   bash scripts/build_ipa.sh
# It needs only Xcode and CMake, no Xcode project. The IPA is not signed by Apple: an iPhone installs it after a tool
# like Sideloadly, AltStore or ESign has signed it. With these variables it is signed here (all three are needed):
#   TOTOYO_IOS_IDENTITY   name of a signing certificate in the keychain
#   TOTOYO_IOS_PROFILE    file with the provisioning profile (.mobileprovision)
#   TOTOYO_IOS_KEYCHAIN   file of the keychain
set -euo pipefail
cd "$(dirname "$0")/.."

# Everything that is said here is kept in a file too. The last lines name the mistakes, if there are any.
if [ -z "${TOTOYO_IOS_LOG:-}" ]; then
  export TOTOYO_IOS_LOG="$PWD/dist/totoyo-ios-log.txt"
  mkdir -p dist
  if bash scripts/build_ipa.sh 2>&1 | tee "$TOTOYO_IOS_LOG"; then rm -f "$TOTOYO_IOS_LOG"; exit 0; fi
  echo "---- What went wrong ----" | tee -a "$TOTOYO_IOS_LOG"
  grep -E "error:|Error:|^Missing" "$TOTOYO_IOS_LOG" | head -n 20 || true
  exit 1
fi

BUNDLE_ID="${TOTOYO_IOS_BUNDLE_ID:-com.totoyo.game}"
MIN_IOS="15.0"
BUILD="${PROJECT_BUILD_NUMBER:-1}"
VERSION="$(sed -n 's/^val appVersion = "\(.*\)"$/\1/p' app/build.gradle.kts)"
[ -n "$VERSION" ] || { echo "The version is missing in app/build.gradle.kts"; exit 1; }
[ "$(uname)" = Darwin ] || { echo "An iPhone app can only be built on a Mac. Codemagic does it:  bash push-totoyo.sh ios"; exit 1; }

# Newer kits than the one of Xcode 26 want apps to be started in another way.
if [ "$(xcrun --sdk iphoneos --show-sdk-version | cut -d. -f1)" -gt 26 ]; then
  OLDER="$(ls -d /Applications/Xcode[-_]26*.app 2>/dev/null | sort -V | tail -n 1 || true)"
  if [ -n "$OLDER" ]; then export DEVELOPER_DIR="$OLDER/Contents/Developer"; fi
fi

# Codemagic has CMake only inside the Android tools.
if ! command -v cmake >/dev/null; then
  for sdk in "${ANDROID_SDK_ROOT:-}" "${ANDROID_HOME:-}" "$HOME/programs/android-sdk-macosx" "$HOME/Library/Android/sdk"; do
    FOUND="$(ls -d "$sdk"/cmake/*/bin 2>/dev/null | sort -V | tail -n 1 || true)"
    [ -n "$sdk" ] && [ -x "$FOUND/cmake" ] && { export PATH="$PATH:$FOUND"; break; }
  done
fi
command -v cmake >/dev/null || HOMEBREW_NO_AUTO_UPDATE=1 brew install cmake

echo "ToToYo $VERSION ($BUILD) for iOS $MIN_IOS or newer, $(xcodebuild -version | tr '\n' ' ')"
OUT="build-ios"
GENERATOR=(); command -v ninja >/dev/null && GENERATOR=(-G Ninja)
cmake -S app/src/main/cpp -B "$OUT" ${GENERATOR[@]+"${GENERATOR[@]}"} \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET="$MIN_IOS" -DCMAKE_BUILD_TYPE=Release -DTOTOYO_VERSION="$VERSION"
cmake --build "$OUT" --parallel "$(sysctl -n hw.ncpu)"

# An app is a folder with the program, the list of its facts, its icons and its files.
APP="$OUT/Payload/ToToYo.app"
rm -rf "$OUT/Payload"; mkdir -p "$APP" dist
cp "$OUT/ToToYo" "$APP/ToToYo"
xcrun strip -x "$APP/ToToYo"
cp -R app/src/main/assets "$APP/assets"
cp ios/icons/AppIcon*@*.png "$APP/"
sed -e "s/@BUNDLE_ID@/$BUNDLE_ID/" -e "s/@VERSION@/$VERSION/" -e "s/@BUILD@/$BUILD/" -e "s/@MIN_IOS@/$MIN_IOS/" ios/Info.plist > "$APP/Info.plist"
# What Xcode writes about itself. Some tools ask for it.
SDK="$(xcrun --sdk iphoneos --show-sdk-version)"
/usr/libexec/PlistBuddy -c "Add :DTPlatformVersion string $SDK" -c "Add :DTSDKName string iphoneos$SDK" "$APP/Info.plist"
plutil -lint "$APP/Info.plist"
plutil -convert binary1 "$APP/Info.plist"
printf 'APPL????' > "$APP/PkgInfo"

if [ -n "${TOTOYO_IOS_IDENTITY:-}" ] && [ -n "${TOTOYO_IOS_PROFILE:-}" ] && [ -n "${TOTOYO_IOS_KEYCHAIN:-}" ]; then
  security cms -D -i "$TOTOYO_IOS_PROFILE" -o "$OUT/profile.plist"
  /usr/libexec/PlistBuddy -x -c "Print :Entitlements" "$OUT/profile.plist" > "$OUT/entitlements.plist"
  # The profile says for which app it is: TEAM.com.example.game, or TEAM.* for every app.
  FULL="$(/usr/libexec/PlistBuddy -c "Print :application-identifier" "$OUT/entitlements.plist")"
  TEAM="${FULL%%.*}"; ID="${FULL#*.}"
  case "$ID" in
    \*) ID="$BUNDLE_ID";;
    *\*) ID="${ID%\*}totoyo";;
  esac
  plutil -replace CFBundleIdentifier -string "$ID" "$APP/Info.plist"
  /usr/libexec/PlistBuddy -c "Set :application-identifier $TEAM.$ID" "$OUT/entitlements.plist"
  cp "$TOTOYO_IOS_PROFILE" "$APP/embedded.mobileprovision"
  codesign --force --sign "$TOTOYO_IOS_IDENTITY" --keychain "$TOTOYO_IOS_KEYCHAIN" --entitlements "$OUT/entitlements.plist" --generate-entitlement-der "$APP"
  codesign --verify --strict "$APP"
  IPA="ToToYo-ios-signed.ipa"
else
  # A signature without a name. Tools for installing put their own in its place.
  codesign --force --sign - "$APP"
  IPA="ToToYo-ios.ipa"
fi

# Nothing that is needed may be missing, and the program must be for phones.
for file in ToToYo Info.plist PkgInfo assets/server.txt assets/needed.txt assets/ui.font assets/maps/forest.txt assets/pictures/loading.png AppIcon60x60@3x.png; do
  [ -s "$APP/$file" ] || { echo "Missing in the app: $file"; exit 1; }
done
[ "$(lipo -archs "$APP/ToToYo")" = arm64 ] || { echo "The program is not for iPhones"; exit 1; }
xcrun vtool -show-build "$APP/ToToYo" | grep -E "platform|minos" | tee "$OUT/platform.txt"
grep -qE "platform (IOS|2)$" "$OUT/platform.txt" || { echo "The program is not for iPhones"; exit 1; }

rm -f "dist/$IPA"
(cd "$OUT" && zip -qry "../dist/$IPA" Payload)
ls -lh "dist/$IPA"
