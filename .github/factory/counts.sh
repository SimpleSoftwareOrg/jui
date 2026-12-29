#!/usr/bin/env bash
# .github/factory/counts.sh [COMMIT]: the counted work of the web core (tools/work, target `work` of budgets.json), held as `ci green` holds a pull
# request alone: no number over its budget, nor over main's plus 2 % (tools/budget/check.sh with JUDGE_ALONE=1, raises/ included). Main's numbers
# are here those of COMMIT (default HEAD), the commit the change began from: counted in a copy of it, once, and kept in buck-out/counts.
# They depend on no machine and no load. GitHub counts the merge with the main of that hour: a number may still be red there when main has become
# cheaper since COMMIT, or when main's own changes and this one are dear only together.
# Exit 0: within, or nothing changed that the core is made of; 1: over, or it cannot be counted.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
root="$PWD" place="$PWD/buck-out/counts" buck2="${BUCK2:-gate/tools/buck2}"
stop() { echo "counts: RED: $*"; exit 1; }
base="$(git rev-parse -q --verify "${1:-HEAD}^{commit}")" || stop "${1:-HEAD} is no commit"
made=(core packages catalogs text render records protocol theme icons platform/web/host platform/web/js platform/web/protocol tools/fonts tools/work tools/budget budgets.json demo/agent
  tools/packages tools/scenario .buckconfig .github/ci/local.buckconfig gate) # how it is built and driven
mapfile -t -O "${#made[@]}" made < <(grep -oE "scenarios/[a-z0-9_/]+\.jsonl" tools/work/pages.mjs | sort -u) # the pages that it opens
changed="$(git diff --no-renames --name-only "$base" -- "${made[@]}" && git ls-files -o --exclude-standard -- "${made[@]}")" || stop "git does not say what changed"
[ -n "$(grep -vE '\.md$|/tests/' <<< "$changed")" ] || { echo "counts: nothing to count"; exit 0; }

count() ( # count TREE OUT.json: only what tools/work/measure.mjs reads of the stage that platform/web/tests/run.sh makes
  stage="$place/stage"
  cd "$1" && rm -rf "$stage" && mkdir -p "$stage/catalogs" "$stage/js" || exit 1
  listing="$("$buck2" build --config-file .github/ci/local.buckconfig --console simple --show-full-output //catalogs/core:wasm //catalogs:release)" || exit 1
  cp "$(awk '$1 == "jui//catalogs/core:wasm" { print $2 }' <<< "$listing")" "$stage/jui.wasm" &&
    cp "$(awk '$1 == "jui//catalogs:release" { print $2 }' <<< "$listing")"/* "$stage/catalogs/" &&
    cp platform/web/js/*.js platform/web/protocol/*.js "$stage/js/" &&
    tools/fonts/web_fonts.sh "$stage/fonts" &&
    tools/work/run.sh "$stage" "$2.new" > "$2.log" && mv "$2.new" "$2"
)
# Buck2 finds its build server by HOME and the folder, also that of a folder above: with a HOME of its own the copy has its own, and `kill` ends no other
drop_copy() { # its build server ends before its files go
  [ ! -d "$place/tree/buck-out/v2" ] || (cd "$place/tree" && HOME="$place/home" timeout -k 5 30 "$buck2" kill) > /dev/null 2>&1
  rm -rf "$place/tree"
}
copy_base() {
  drop_copy && mkdir -p "$place/tree/gate" && git archive "$base" | tar -x -C "$place/tree" &&
    git -C gate archive "$(git rev-parse "$base:gate")" | tar -x -C "$place/tree/gate" || return 1
  [ ! -d gate/toolchains/prefetched ] || cp -rs "$root/gate/toolchains/prefetched" "$place/tree/gate/toolchains/"
}
record() { jq '{commit: "here", targets: {work: del(.target)}}' "$1"; }

mkdir -p "$place" || stop "$place cannot be written"
before="$place/$base.json"
if [ ! -s "$before" ]; then
  trap drop_copy EXIT
  trap 'exit 1' TERM INT HUP
  copy_base || stop "no copy of $base (is the disk full?)"
  HOME="$place/home" count "$place/tree" "$before" || stop "the work of $base cannot be counted"
  drop_copy # its build server would hold memory while this tree is counted
  echo "counted $base in $SECONDS s"
fi
rm -f "$place/here.json"
count . "$place/here.json" || stop "the work of this tree cannot be counted"
record "$before" > "$place/before.record" && record "$place/here.json" > "$place/here.record" &&
  jq '.targets |= {work}' budgets.json > "$place/budgets" || stop "the numbers cannot be read"
if ! JUDGE_ALONE=1 tools/budget/check.sh "$place/here.record" "$place/budgets" "$place/before.record" > "$place/table.md"; then
  grep -F '| OVER' "$place/table.md" # the change column is against COMMIT
  stop "the core does more work than before, see the lines above; again: .github/factory/counts.sh${1:+ $1}"
fi
echo "counts: $(jq '.targets.work | length' "$place/here.record") numbers of work within budgets.json and what they were before"
