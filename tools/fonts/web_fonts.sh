#!/usr/bin/env bash
# tools/fonts/web_fonts.sh OUT: copies the committed font chunks into OUT and writes OUT/fonts.json, the web driver's font manifest
# (platform/web/js/render_host.js, handFonts): `files` in the core's file order (faces.tsv rows, then the icon font, core/host/fonts.h), and per family the
# files to hand in, Latin regular and strong and the icons first. The chunk names carry their content hash, so OUT may be cached forever.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:?give the output directory}"
mkdir -p "$out"
names=()
while IFS=$'\t' read -r chunk family _; do
  [ "$chunk" = chunk ] || [ "$family" = noto-sans-mono ] || names+=("$chunk")
done < "$here/chunks/faces.tsv"
names+=("$(cd "$here/chunks" && ls icons-material-*.ttf)")
[ "${#names[@]}" = 13 ] || { echo "web_fonts: expected 13 chunks, found ${#names[@]}" >&2; exit 1; }
for name in "${names[@]}"; do cp "$here/chunks/$name" "$out/"; done
list="$(printf '"%s",' "${names[@]}")"
cat > "$out/fonts.json" <<JSON
{"default": "noto", "families": {"noto": [0, 3, 12, 1, 4, 2, 5], "roboto": [6, 9, 12, 7, 10, 8, 11]}, "files": [${list%,}]}
JSON
