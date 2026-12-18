#!/usr/bin/env bash
# tools/web/tests/minify_test.sh: tools/web/minify.sh is deterministic, shrinks every module, and keeps the exports other modules and the page import.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; failed=1; }

"$root/tools/web/minify.sh" "$root/platform/web/js" "$work/first"
"$root/tools/web/minify.sh" "$root/platform/web/js" "$work/second"
if diff -r "$work/first" "$work/second" > /dev/null; then ok "two runs write the same bytes"; else bad "two runs differ"; fi
for file in "$root"/platform/web/js/*.js; do
  name="$(basename "$file")"
  if [ "$(wc -c < "$work/first/$name")" -lt "$(wc -c < "$file")" ]; then ok "$name shrinks"; else bad "$name does not shrink"; fi
done
exports() { node --input-type=module -e "const m = await import('$1'); console.log(Object.keys(m).sort().join(' '))"; }
for name in records.js keys.js channel.js input.js preferences.js; do
  if [ "$(exports "$root/platform/web/js/$name")" = "$(exports "$work/first/$name")" ]; then ok "$name keeps its exports"; else bad "$name changes its exports"; fi
done
exit "$failed"
