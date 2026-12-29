#!/usr/bin/env bash
# Checks that an APK really contains the game library for both phone types, the font and the start picture, and no game data.
# Usage: scripts/check_apk.sh path/to/app.apk path/to/ndk
set -euo pipefail

apk="$1"
ndk="$2"
nm="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-nm"
# GameActivity's Java code looks this function up by name when the app starts.
entry="Java_com_google_androidgamesdk_GameActivity_initializeNativeCode"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
unzip -q "$apk" 'lib/*' 'assets/*' -d "$work"

for asset in ui.font needed.txt pictures/loading.png pictures/loading.txt maps/forest.txt; do
    if [[ ! -s "$work/assets/$asset" ]]; then
        echo "Missing assets/$asset in $apk" >&2
        exit 1
    fi
done

# The app is small on purpose: the data comes from the server.
while read -r name; do
    [[ -z "$name" ]] && continue
    if [[ -e "$work/assets/$name" ]]; then
        echo "assets/$name belongs into the folder content, not into the app" >&2
        exit 1
    fi
    if [[ ! -s "$(dirname "$0")/../content/$name" ]]; then
        echo "content/$name is missing, the game would not start" >&2
        exit 1
    fi
done < "$work/assets/needed.txt"

for abi in arm64-v8a armeabi-v7a; do
    for library in libtotoyo.so libc++_shared.so; do
        if [[ ! -f "$work/lib/$abi/$library" ]]; then
            echo "Missing lib/$abi/$library in $apk" >&2
            exit 1
        fi
    done
    "$nm" -D --defined-only "$work/lib/$abi/libtotoyo.so" > "$work/symbols.txt"
    if ! grep -q " $entry\$" "$work/symbols.txt"; then
        echo "lib/$abi/libtotoyo.so does not export $entry" >&2
        exit 1
    fi
    echo "OK: $abi"
done
