#!/usr/bin/env bash
# .github/ci/wasm_opt_restored.sh: a wasm-opt restored from the Actions cache that is not the pinned one is thrown away here, with a warning, and the
# build downloads the archive as it does without an entry. tools/packages/wasm_opt.sh holds what it takes to the pin in any case. Run from the root
# of a checkout, after the restore (.github/actions/llvm-tree).
set -euo pipefail
script=tools/packages/wasm_opt.sh
pin() { sed -n "s/^$1=\"\(.*\)\"\$/\1/p" "$script"; }
version="$(pin version)" sum="$(pin program_sha256)"
[ -n "$version" ] && [ -n "$sum" ] || { echo "wasm_opt_restored: $script names no version or no SHA-256 of the program" >&2; exit 1; }
place="gate/toolchains/prefetched/jui-tools/binaryen-$version/bin/wasm-opt"
[ -f "$place" ] || { echo "wasm_opt_restored: none at $place, the archive is downloaded"; exit 0; }
if [ "$(sha256sum < "$place" | cut -d ' ' -f 1)" = "$sum" ]; then echo "wasm_opt_restored: $version is the pinned one"; exit 0; fi
echo "::warning title=wasm-opt::the restored wasm-opt is not the pinned one: thrown away, the archive is downloaded"
rm -f "$place"
