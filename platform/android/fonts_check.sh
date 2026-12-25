#!/usr/bin/env bash
# platform/android/fonts_check.sh: the font chunks the Android app fetches (platform/android/src/chunks.c: Roboto Regular and Medium,
# Latin, Cyrillic and Greek, the Material theme's faces) are the ones tools/fonts/chunks/faces.tsv pins, by file name and SHA-256, and
# every file name ends with the first 12 hex digits of its SHA-256; the icon font asset (android_icons, packaged in the APK) is
# tools/fonts/chunks' file with that SHA-256. Run from anywhere. Exit 0: they agree; 1: they do not.
set -euo pipefail
export LC_ALL=C
root="$(cd "$(dirname "$0")/../.." && pwd)"
table="$root/platform/android/src/chunks.c"
faces="$root/tools/fonts/chunks/faces.tsv"
wanted="$(awk -F'\t' 'NR > 1 && $2 == "roboto" && ($3 == "regular" || $3 == "medium") && $4 ~ /^(latin|cyrillic|greek)$/ { print $1, $9 }' "$faces" | sort)"
read_chunks() {
  awk -v want_icons="$1" '
    function flush() {
      if (name != "" && in_icons == want_icons) print name, hex
      name = ""; hex = ""
    }
    /^const struct android_chunk android_icons/ { flush(); in_icons = 1 }
    /"[^"]+\.ttf"/ { flush(); match($0, /"[^"]+\.ttf"/); name = substr($0, RSTART + 1, RLENGTH - 2); next }
    /0x[0-9a-f]{2}/ { line = $0; gsub(/0x/, "", line); gsub(/[{},; ]/, "", line); hex = hex line }
    END { flush() }
  ' "$table"
}
listed="$(read_chunks 0 | sort)"
status=0
if [ -z "$wanted" ] || [ "$wanted" != "$listed" ]; then
  echo "fonts_check: platform/android/src/chunks.c and tools/fonts/chunks/faces.tsv disagree (< faces.tsv, > chunks.c):" >&2
  diff <(echo "$wanted") <(echo "$listed") >&2 || true
  status=1
fi
while read -r name digest; do
  [ -n "$name" ] || continue
  suffix="${name%.ttf}"
  suffix="${suffix##*-}"
  if [ "$suffix" != "${digest:0:12}" ]; then
    echo "fonts_check: $name does not end with the first 12 hex digits of its SHA-256 $digest" >&2
    status=1
  fi
done <<< "$listed"
icons="$(read_chunks 1)"
read -r icon_name icon_digest <<< "$icons"
if [ -z "$icons" ] || [ "$(sha256sum < "$root/tools/fonts/chunks/$icon_name" | cut -d' ' -f1)" != "$icon_digest" ] || ! cmp -s "$root/platform/android/$icon_name" "$root/tools/fonts/chunks/$icon_name"; then
  echo "fonts_check: the icon font asset ($icons) is not tools/fonts/chunks' file with that SHA-256" >&2
  status=1
fi
[ "$status" = 0 ] && echo "fonts_check: $(wc -l <<< "$listed") Android chunks match faces.tsv"
exit "$status"
