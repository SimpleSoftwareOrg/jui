#!/usr/bin/env bash
# tools/scenario/js/unknown_keys.mjs: names a misspelt key with the nearest known one, and passes the older names and an allowed key.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
catalog=https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json
surface='{"version": "1.0", "createSurface": {"surfaceId": "main", "catalogId": "'"$catalog"'"}}'
page() { printf '%s\n' "$@" > "$work/page.jsonl"; }
text() { printf '{"version": "1.0", "updateComponents": {"surfaceId": "main", "components": [{"id": "t", "component": "Text", %s}]}}' "$1"; }
run() { code=0; node "$root/tools/scenario/js/unknown_keys.mjs" "$work/page.jsonl" > "$work/out" || code=$?; }
failed() { echo "unknown_keys_test: $1" >&2; cat "$work/out" >&2; exit 1; }

page "$surface" "$(text '"text": "a", "varient": "h1"')"
run
[ "$code" = 1 ] && grep -q 'page.jsonl:2: Text t: unknown key "varient", nearest: "variant"' "$work/out" || failed "a misspelt key passes (exit $code)"
page '// a remark, "varient"' "$surface" '  // another' "$(text '"text": "a", "varient": "h1"')"
run
[ "$code" = 1 ] && grep -q 'page.jsonl:4: Text t: unknown key "varient"' "$work/out" || failed "a page with remarks is not read, or its misspelt key passes (exit $code)"
page "$surface" "$(text '"text": "a", "accessibility": {"label": "b"}, "metadata": {}, "checks": [], "weight": 1')"
run
[ "$code" = 0 ] || failed "the older names are refused (exit $code)"
unknown="$(text '"text": "a"')"
page "$surface" "${unknown/\"Text\"/\"Txet\"}"
run
[ "$code" = 1 ] && grep -q 'page.jsonl:2: Txet t: unknown component' "$work/out" || failed "a component no catalog has passes (exit $code)"
page '{"scenario": {"unknownKeys": ["Text.onPurpose"]}}' "$surface" "$(text '"text": "a", "onPurpose": 1')"
run
[ "$code" = 0 ] || failed "a key the header allows is refused (exit $code)"
