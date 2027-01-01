#!/usr/bin/env bash
# platform/web/gl/budget.sh OUT: the budget numbers of the driver's eleven files that are loaded late or only by some pages, written to OUT as one ledger fragment:
# platform/web/js/gl.js, the WebGL2 backend, when WebGPU is missing (#73), platform/web/js/record_stream.js on a page without a protocol,
# platform/web/js/signs.js on a page with an emoji (#106),
# platform/web/js/start_line.js on a page that has not started (#1545), platform/web/js/pictures.js on a page with an Image (#265), platform/web/js/tile.js on a canvas inside a longer page (#1738), platform/web/js/replay.js on a page that records (#265), and
# platform/web/js/text_input.js, which every page loads after its first picture (#1997), platform/web/js/felt.js on a page that measures how long a person waits (#1692), platform/web/js/faces.js on a page on which a finger edits a field (#290), and platform/web/js/a11y.js, which every page loads after its first picture. They are left out of the JS that every page with an agent loads (wasm32 ships_except) and held to their own lines, webgl2 in budgets.json.
# Bytes as tools/budget/measure.sh counts them: minified, then gzip -9.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
out="$1"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir "$work/js"
cp "$root/platform/web/js/a11y.js" "$root/platform/web/js/gl.js" "$root/platform/web/js/record_stream.js" "$root/platform/web/js/signs.js" "$root/platform/web/js/start_line.js" "$root/platform/web/js/pictures.js" "$root/platform/web/js/tile.js" "$root/platform/web/js/replay.js" "$root/platform/web/js/text_input.js" "$root/platform/web/js/felt.js" "$root/platform/web/js/faces.js" "$root/platform/web/js/own_names.txt" "$work/js/"
"$root/tools/web/minify.sh" "$work/js" "$work/minified"
bytes="$(wc -c < "$work/minified/gl.js")"
gz="$(gzip -9 -n -c "$work/minified/gl.js" | wc -c)"
record="$(gzip -9 -n -c "$work/minified/record_stream.js" | wc -c)"
signs="$(gzip -9 -n -c "$work/minified/signs.js" | wc -c)"
start_line="$(gzip -9 -n -c "$work/minified/start_line.js" | wc -c)"
pictures="$(gzip -9 -n -c "$work/minified/pictures.js" | wc -c)"
tile="$(gzip -9 -n -c "$work/minified/tile.js" | wc -c)"
replay="$(gzip -9 -n -c "$work/minified/replay.js" | wc -c)"
felt="$(gzip -9 -n -c "$work/minified/felt.js" | wc -c)"
faces="$(gzip -9 -n -c "$work/minified/faces.js" | wc -c)"
text_input="$(gzip -9 -n -c "$work/minified/text_input.js" | wc -c)"
a11y="$(gzip -9 -n -c "$work/minified/a11y.js" | wc -c)"
jq -c -n --argjson bytes "$bytes" --argjson gz "$gz" --argjson record "$record" --argjson signs "$signs" --argjson start_line "$start_line" --argjson pictures "$pictures" --argjson tile "$tile" --argjson replay "$replay" --argjson text_input "$text_input" --argjson felt "$felt" --argjson faces "$faces" --argjson a11y "$a11y" \
  '{target: "webgl2", artefact: "platform/web/js/gl.js, minified", js_bytes: $bytes, js_gz_bytes: $gz, record_stream_gz_bytes: $record, signs_gz_bytes: $signs, start_line_gz_bytes: $start_line, pictures_gz_bytes: $pictures, tile_gz_bytes: $tile, replay_gz_bytes: $replay, text_input_gz_bytes: $text_input, felt_gz_bytes: $felt, faces_gz_bytes: $faces, a11y_gz_bytes: $a11y}' > "$out"
echo "webgl2: gl.js $bytes B minified, $gz B gz; record_stream.js $record B gz; signs.js $signs B gz; start_line.js $start_line B gz; pictures.js $pictures B gz; tile.js $tile B gz; replay.js $replay B gz; text_input.js $text_input B gz; felt.js $felt B gz; faces.js $faces B gz; a11y.js $a11y B gz"
