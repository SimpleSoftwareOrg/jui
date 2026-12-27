#!/usr/bin/env bash
# .github/ci/wasm_opt_kept.sh: puts the pinned wasm-opt at the place where tools/packages/wasm_opt.sh looks before it downloads, for the Actions
# cache (nightly.yml, job llvm-tree). Then it lets the script take it from there with an address that has nothing: a place that the script does not
# read would be saved for nothing, and every job would go on downloading. Run from the root of a checkout, after setup.sh.
set -euo pipefail
script=tools/packages/wasm_opt.sh
version="$(sed -n 's/^version="\(.*\)"$/\1/p' "$script")"
place="gate/toolchains/prefetched/jui-tools/binaryen-$version/bin/wasm-opt"
mkdir -p "$(dirname "$place")"
"$script" "$place"
again="$(mktemp)"
trap 'rm -f "$again"' EXIT
WASM_OPT_URL=file:///nothing WASM_OPT_RETRIES=0 "$script" "$again"
cmp "$place" "$again"
echo "wasm_opt_kept: $version, $(stat -c %s "$place") bytes, is taken from its place"
