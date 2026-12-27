#!/usr/bin/env bash
# tools/packages/tests/wasm_opt_test.sh: wasm_opt.sh takes no file but the pinned one: an archive or a kept program with a wrong SHA-256, or no archive at
# all, stops it, and nothing is written. Needs no network. Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
version="$(sed -n 's/^version="\(.*\)"$/\1/p' "$here/../wasm_opt.sh")"
mkdir -p "$work/binaryen-$version/bin"
printf '#!/bin/sh\necho wasm-opt version 134\n' > "$work/binaryen-$version/bin/wasm-opt"
chmod 755 "$work/binaryen-$version/bin/wasm-opt"
tar -czf "$work/wrong.tar.gz" -C "$work" "binaryen-$version"
stopped() { # stopped NAME WORDS KEPT URL
  local code=0
  WASM_OPT_RETRIES=0 WASM_OPT_KEPT="$3" WASM_OPT_URL="$4" bash "$here/../wasm_opt.sh" "$work/out" 2> "$work/err" || code=$?
  if [ "$code" = 1 ] && grep -qF -- "$2" "$work/err" && [ ! -e "$work/out" ]; then echo "ok   $1"; else echo "FAIL $1 (exit $code): $(cat "$work/err")"; failed=1; fi
}
stopped "an archive with a wrong SHA-256" "wrong.tar.gz does not match the pinned SHA-256" "$work/none" "file://$work/wrong.tar.gz"
stopped "a kept program with a wrong SHA-256" "bin/wasm-opt does not match the pinned SHA-256" "$work/binaryen-$version/bin/wasm-opt" "file://$work/none"
stopped "no archive and no kept program" "does not come, and there is no" "$work/none" "file://$work/none"
exit "$failed"
