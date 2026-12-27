#!/usr/bin/env bash
# tools/ci/tests/kept_test.sh: the night (nightly.yml, job llvm-tree) saves on main only, under the keys and paths that .github/actions/llvm-tree
# reads: with another key or path every job would download again and stay green. And a restored wasm-opt with a wrong SHA-256 is thrown away with a
# warning, so that the build asks for the archive, while the pinned one stays (.github/ci/wasm_opt_restored.sh). Needs no network.
set -uo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
check() { # check NAME WANTED GOT
  if [ "$2" = "$3" ] && [ -n "$2" ]; then echo "ok   $1"; else printf 'FAIL %s\n  wanted: %s\n  got:    %s\n' "$1" "$2" "$3"; failed=1; fi
}
steps() { # steps KIND: "path | key" of each step of standard input that uses actions/cache/KIND
  awk -v kind="actions/cache/$1@" '
    /^ *(- )?uses:/ { on = index($0, kind) > 0 }
    on && /^ *path: / { sub(/^ *path: /, ""); path = $0 }
    on && /^ *key: / { sub(/^ *key: /, ""); print path " | " $0; on = 0 }' | sort
}
job() { awk -v name="  $1:" '$0 == name { on = 1; next } /^  [a-z-]+:$/ { on = 0 } on' "$root/.github/workflows/nightly.yml"; }
action="$root/.github/actions/llvm-tree/action.yml"
read_there="$(steps restore < "$action")"
check "two things are read" 2 "$(grep -c ' | ' <<< "$read_there")"
check "the night saves what the jobs read" "$read_there" "$(job llvm-tree | steps save)"
check "the night looks for what it saves" "$read_there" "$(job llvm-tree | steps restore)"
check "the night saves from main only" "github.ref == 'refs/heads/main'" "$(job llvm-tree | sed -n "s/^    if: \${{ \(github.ref == '[a-z/]*'\) && ([^|]*|| 'all') == 'all' }}\$/\1/p")"
check "the action looks at wasm-opt after it is restored" "wasm-opt- wasm_opt_restored.sh" \
  "$(grep -o 'wasm-opt-\|run: .github/ci/wasm_opt_restored.sh' "$action" | sed 's#.*/##' | tr '\n' ' ' | sed 's/ $//')"
check "the page of the demo reads it before it builds" "llvm-tree build.sh" \
  "$(grep -o 'uses: ./.github/actions/llvm-tree\|" site/build.sh "' "$root/.github/workflows/pages.yml" | tr -d '" ' | sed 's#.*/##' | tr '\n' ' ' | sed 's/ $//')"

mkdir -p "$work/tools/packages"
cd "$work" || exit 1
echo "the pinned program" > good
sum="$(sha256sum < good | cut -d ' ' -f 1)"
sed "s/^program_sha256=.*/program_sha256=\"$sum\"/" "$root/tools/packages/wasm_opt.sh" > tools/packages/wasm_opt.sh
version="$(sed -n 's/^version="\(.*\)"$/\1/p' tools/packages/wasm_opt.sh)"
place="gate/toolchains/prefetched/jui-tools/binaryen-$version/bin/wasm-opt"
mkdir -p "$(dirname "$place")"
restored() { "$root/.github/ci/wasm_opt_restored.sh" > said 2>&1; echo "$? $(grep -c '^::warning' said) $([ -f "$place" ] && echo stays || echo gone)"; }
taken() { WASM_OPT_URL=file:///nothing WASM_OPT_RETRIES=0 bash tools/packages/wasm_opt.sh out > said 2>&1; echo "$? $(grep -o 'file:///nothing does not come' said)"; }
cp good "$place"
check "the pinned program stays" "0 0 stays" "$(restored)"
check "and the build takes it" "0 " "$(taken)"
echo "torn" > "$place"
check "another one is thrown away with a warning" "0 1 gone" "$(restored)"
check "and the build asks for the archive" "1 file:///nothing does not come" "$(taken)"
check "without an entry nothing is said" "0 0 gone" "$(restored)"
exit "$failed"
