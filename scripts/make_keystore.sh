#!/usr/bin/env bash
# Makes the signing key for the release APK, once, and gives it to GitHub as encrypted secrets.
#   bash make-keystore.sh
# On a phone (Termux):  pkg install openjdk-17 gh
#
# The key stays in ~/totoyo-keys and is never written into the repo. Run it again at any time: an
# existing key is used again and never replaced.
set -euo pipefail

OWNER="${OWNER:-kimlong2991-collab}"          # other account: OWNER=name bash make-keystore.sh
REPO="${REPO:-ToToYo}"
KEYS="${KEYS:-$HOME/totoyo-keys}"
STORE="$KEYS/totoyo-release.jks"
SECRET="$KEYS/password.txt"
ALIAS="totoyo"

for t in keytool gh base64; do
  command -v "$t" >/dev/null || { echo "Missing $t: run  pkg install openjdk-17 gh"; exit 1; }
done
if git -C "$(dirname "$KEYS")" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
  echo "The folder for the key is inside a git repo. Choose another one:  KEYS=/other/folder bash $0"; exit 1
fi

trap 'stty echo 2>/dev/null || true' EXIT
printf "GitHub token (hidden): "
stty -echo 2>/dev/null || true; read -r GH_TOKEN; stty echo 2>/dev/null || true; echo
[ -n "$GH_TOKEN" ] || { echo "No token"; exit 1; }
export GH_TOKEN GH_PROMPT_DISABLED=1
if ! NAMES="$(gh secret list --repo "$OWNER/$REPO" 2>/dev/null)"; then
  echo "Cannot reach the secrets of $OWNER/$REPO."
  echo "Push the game first. The token needs the permission 'repo' (classic) or 'Secrets: read and write'."
  exit 1
fi

umask 077
mkdir -p "$KEYS"
if [ -f "$STORE" ] && [ -f "$SECRET" ]; then
  echo "Using your key in $KEYS"
elif [ -e "$STORE" ]; then
  echo "The key is in $KEYS, but password.txt is missing. Put your backup there, then run this again."; exit 1
else
  if printf '%s' "$NAMES" | grep -q '^TOTOYO_KEYSTORE_BASE64'; then
    # Another key would make updates of the installed app impossible.
    echo "GitHub already has a signing key, but this phone does not."
    echo "With a NEW key, phones must delete the release app before they can install the next one."
    printf "Make a new key anyway? Type yes: "; read -r ANSWER
    [ "$ANSWER" = yes ] || { echo "Nothing changed. Copy your old totoyo-keys folder to $KEYS."; exit 1; }
  fi
  PASS="$(head -c 24 /dev/urandom | base64 | tr -d '/+=\n')"
  export PASS
  echo "Making a new key, this takes a moment..."
  # The password is written first and the key gets its name last, so a stop in the middle leaves
  # nothing that looks finished.
  NEW="$KEYS/new-$$.jks"
  printf '%s\n' "$PASS" > "$SECRET"
  keytool -genkeypair -keystore "$NEW" -storetype PKCS12 -alias "$ALIAS" -keyalg RSA -keysize 4096 \
    -validity 10950 -dname "CN=ToToYo, O=ToToYo, C=KH" -storepass:env PASS -keypass:env PASS >/dev/null 2>&1 ||
    { echo "keytool could not make the key"; exit 1; }
  mv "$NEW" "$STORE"
fi
PASS="$(cat "$SECRET")"
export PASS
keytool -list -keystore "$STORE" -alias "$ALIAS" -storepass:env PASS >/dev/null 2>&1 ||
  { echo "The password in $SECRET does not fit the key"; exit 1; }

# gh encrypts every value on this phone before it is sent.
put() { gh secret set "$1" --repo "$OWNER/$REPO" >/dev/null || { echo "Could not set $1"; exit 1; }; echo "  $1"; }
echo "Giving the key to GitHub:"
base64 < "$STORE" | tr -d '\n' | put TOTOYO_KEYSTORE_BASE64
printf '%s' "$PASS" | put TOTOYO_KEYSTORE_PASSWORD
printf '%s' "$ALIAS" | put TOTOYO_KEY_ALIAS
printf '%s' "$PASS" | put TOTOYO_KEY_PASSWORD

echo
echo "Your key: $KEYS"
echo "KEEP A COPY of this folder in a safe, private place. If you lose it, you can never update the"
echo "release app again. Do not share it and do not put it on GitHub."
echo
if gh workflow run android.yml --repo "$OWNER/$REPO" >/dev/null 2>&1; then
  echo "A release build has started: https://github.com/$OWNER/$REPO/actions"
else
  echo "Now push the game again (push-totoyo.sh), or press 'Run workflow' at https://github.com/$OWNER/$REPO/actions"
fi
echo "When it is green, download ToToYo-release-apk."
