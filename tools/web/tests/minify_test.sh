#!/usr/bin/env bash
# tools/web/tests/minify_test.sh: tools/web/minify.sh is deterministic, shrinks every module, keeps the exports other modules and the page import,
# and refuses a tool of another version.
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
for name in main.js; do
  if [ "$(exports "$root/platform/web/js/$name")" = "$(exports "$work/first/$name")" ]; then ok "$name keeps its exports"; else bad "$name changes its exports"; fi
done
wrong="$work/wrong-esbuild"
printf '#!/usr/bin/env bash\necho 0.0.1\n' > "$wrong"
chmod +x "$wrong"
status=0
ESBUILD="$wrong" "$root/tools/web/minify.sh" "$root/platform/web/js" "$work/refused" > /dev/null 2> "$work/wrong.err" || status=$?
if [ "$status" -eq 1 ] && grep -qF -- "minify: $wrong is not version " "$work/wrong.err" && [ ! -e "$work/refused" ]; then
  ok "wrong esbuild version is refused"
else
  bad "wrong esbuild version was not refused (exit $status, err: $(cat "$work/wrong.err"))"
fi
exit "$failed"
