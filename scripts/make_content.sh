#!/usr/bin/env bash
# Checks the folder "content" and writes what phones download:
#   bash scripts/make_content.sh OUTPUT [REVISION]
# OUTPUT/content-1.txt is the list, OUTPUT/files/ has one file for each different content, named by its sum.
# OUTPUT/phone/ is the same as on a phone after the download, for tests and for the PC version.
# The server does the same work, so this script is only for tests on a computer. "content" comes with ToToYo-server.zip.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="${1:?folder for the result}"; REVISION="${2:-1}"
[[ "$REVISION" =~ ^[1-9][0-9]*$ ]] || { echo "The revision must be a number"; exit 1; }
[ -f content/catalog.txt ] && [ -f content/update.txt ] || { echo "content/catalog.txt or content/update.txt is missing"; exit 1; }
mkdir -p "$OUT/files" "$OUT/phone"
LIST="$OUT/content-1.txt"
{ echo "totoyo-content=1"; echo "revision=$REVISION"; grep -E '^(title|news)=' content/update.txt | tr -d '\r'; } > "$LIST"
while IFS= read -r file; do
  name="${file#content/}"
  [[ "$name" =~ ^[a-z0-9_./-]+$ ]] || { echo "Only small letters, numbers, _ - . in names: $name"; exit 1; }
  size=$(wc -c < "$file"); size=$((size))
  [ "$size" -gt 0 ] && [ "$size" -le 67108864 ] || { echo "Empty or larger than 64 MB: $name"; exit 1; }
  sum=$(sha256sum "$file" | cut -d' ' -f1)
  cp "$file" "$OUT/files/$sum.bin"; cp "$file" "$OUT/phone/$sum.bin"
  echo "file=$sum $size $name" >> "$LIST"
done < <(find content -type f ! -name '*.md' ! -name update.txt | LC_ALL=C sort)
cp "$LIST" "$OUT/phone/installed.txt"
echo "$(grep -c '^file=' "$LIST") files, $(du -ch "$OUT"/files/*.bin | tail -n 1 | cut -f1), revision $REVISION"
