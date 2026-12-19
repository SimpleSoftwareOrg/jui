#!/usr/bin/env bash
# platform/web/gl/budget.sh OUT: the budget numbers of the WebGL2 fallback backend (#73), written to OUT as one ledger fragment. Only
# platform/web/js/gl.js counts: it is loaded when WebGPU is missing, so it is left out of the WebGPU path's JS (wasm32 ships_except) and
# held to its own line, webgl2 in budgets.json. js_bytes and js_gz_bytes as tools/budget/measure.sh counts them: minified, then gzip -9.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
out="$1"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir "$work/js"
cp "$root/platform/web/js/gl.js" "$work/js/"
"$root/tools/web/minify.sh" "$work/js" "$work/minified"
bytes="$(wc -c < "$work/minified/gl.js")"
gz="$(gzip -9 -n -c "$work/minified/gl.js" | wc -c)"
jq -c -n --argjson bytes "$bytes" --argjson gz "$gz" \
  '{target: "webgl2", artefact: "platform/web/js/gl.js, minified", js_bytes: $bytes, js_gz_bytes: $gz}' > "$out"
echo "webgl2: gl.js $bytes B minified, $gz B gz"
