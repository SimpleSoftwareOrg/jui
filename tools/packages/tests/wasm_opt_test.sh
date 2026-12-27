#!/usr/bin/env bash
# tools/packages/tests/wasm_opt_test.sh: wasm_opt.sh takes no file but the pinned one: an archive or a kept program with a wrong SHA-256, or no archive at
# all, stops it, and nothing is written. Without a kept program, curl gets --connect-timeout 20 and retries. Needs no network. Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
version="$(sed -n 's/^version="\(.*\)"$/\1/p' "$here/../wasm_opt.sh")"
mkdir -p "$work/binaryen-$version/bin" "$work/bin"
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
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s/curl.args"\nexit 1\n' "$work" > "$work/bin/curl"
chmod 755 "$work/bin/curl"
code=0
PATH="$work/bin:$PATH" WASM_OPT_KEPT="$work/none" WASM_OPT_URL="file://$work/missing.tar.gz" bash "$here/../wasm_opt.sh" "$work/out" 2> "$work/err" || code=$?
if [ "$code" = 1 ] && [ ! -e "$work/out" ] && [ -f "$work/curl.args" ] \
  && grep -A1 -xF -- "--connect-timeout" "$work/curl.args" | grep -qxF "20" \
  && grep -A1 -xF -- "--retry" "$work/curl.args" | grep -qxF "5" \
  && grep -qxF -- "--retry-all-errors" "$work/curl.args" \
  && grep -qxF -- "file://$work/missing.tar.gz" "$work/curl.args"; then
  echo "ok   without a kept program, download uses --connect-timeout 20 and retries"
else
  echo "FAIL without a kept program, download uses --connect-timeout 20 and retries (exit $code): $(cat "$work/curl.args" 2>/dev/null || true) $(cat "$work/err")"; failed=1
fi
exit "$failed"
