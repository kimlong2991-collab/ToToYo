#!/usr/bin/env bash
# Builds dist/ToToYo-ios-signed.ipa on Codemagic with your own Apple certificate. It comes from the variable group
# "ios_signing" and is only on the build machine, in a keychain that is deleted at the end.
set -euo pipefail
cd "$(dirname "$0")/.."

for name in TOTOYO_IOS_P12_BASE64 TOTOYO_IOS_P12_PASSWORD TOTOYO_IOS_PROFILE_BASE64; do
  [ -n "${!name:-}" ] || { echo "error: the secret variable $name is missing in the group ios_signing"; exit 1; }
done

PLACE="$(mktemp -d)"
export TOTOYO_IOS_KEYCHAIN="$PLACE/totoyo.keychain-db" TOTOYO_IOS_PROFILE="$PLACE/totoyo.mobileprovision"
trap 'security delete-keychain "$TOTOYO_IOS_KEYCHAIN" 2>/dev/null || true; rm -rf "$PLACE"' EXIT
printf '%s' "$TOTOYO_IOS_P12_BASE64" | base64 --decode > "$PLACE/totoyo.p12"
printf '%s' "$TOTOYO_IOS_PROFILE_BASE64" | base64 --decode > "$TOTOYO_IOS_PROFILE"

KEY="$(uuidgen)"
security create-keychain -p "$KEY" "$TOTOYO_IOS_KEYCHAIN"
security set-keychain-settings -lut 3600 "$TOTOYO_IOS_KEYCHAIN"
security unlock-keychain -p "$KEY" "$TOTOYO_IOS_KEYCHAIN"
security import "$PLACE/totoyo.p12" -k "$TOTOYO_IOS_KEYCHAIN" -P "$TOTOYO_IOS_P12_PASSWORD" -T /usr/bin/codesign
security set-key-partition-list -S apple-tool:,apple: -s -k "$KEY" "$TOTOYO_IOS_KEYCHAIN" > /dev/null
security list-keychains -d user -s "$TOTOYO_IOS_KEYCHAIN" login.keychain-db
TOTOYO_IOS_IDENTITY="$(security find-identity -v -p codesigning "$TOTOYO_IOS_KEYCHAIN" | awk 'NR == 1 && /"/ { print $2 }')"
[ -n "$TOTOYO_IOS_IDENTITY" ] || { echo "error: the .p12 file has no valid signing certificate"; exit 1; }
export TOTOYO_IOS_IDENTITY
bash scripts/build_ipa.sh
