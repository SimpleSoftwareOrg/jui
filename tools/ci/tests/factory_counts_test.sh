#!/usr/bin/env bash
# tools/ci/tests/factory_counts_test.sh: .github/factory/counts.sh is red when the core does more than 2 % more work than at the commit the change began
# from, over a budget, and when something cannot be built or counted; .github/factory/conformance.sh when a suite, a table or the build is red, and
# without a2ui's files it says that it did not run. The builds, the count and the suites are stand-ins in a small repository, tools/budget/check.sh is the
# real one. factory_check_test.sh calls it.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export SAID="$work"
mkdir -p "$work/repo" && cd "$work/repo"
mkdir -p .github/factory core/tests docs demo tools/{budget/raises,work,fonts,catalog/tests} platform/web/{js,protocol} conformance scenarios/demo gate/toolchains/prefetched
cp "$root"/.github/factory/{counts,conformance}.sh .github/factory/
cp "$root"/tools/budget/{check.sh,tolerance.jq} tools/budget/
program() { printf '#!/usr/bin/env bash\n%s\n' "$2" > "$1" && chmod +x "$1"; }
# the core is the text of core/a.c: the number of its work; the pages say which scenario they open
program "$work/buck2" 'echo "$1 $PWD" >> "$SAID/built"; echo "$HOME" >> "$SAID/homes.${PWD//\//_}"; [ "$1" = build ] || exit 0; mkdir -p buck-out/v2/release
grep -qE "^[0-9.]+$" core/a.c || { echo "Action failed: core"; exit 3; }
cp core/a.c buck-out/v2/a.wasm; echo x > buck-out/v2/release/x.wasm; echo "jui//catalogs/core:wasm $PWD/buck-out/v2/a.wasm"; echo "jui//catalogs:release $PWD/buck-out/v2/release"'
program tools/fonts/web_fonts.sh 'mkdir "$1"'
program tools/work/run.sh '[ -f "$1/js/a.js" ] && [ -f "$1/js/b.js" ] && [ -f "$1/catalogs/x.wasm" ] && [ -d "$1/fonts" ] && echo "{\"target\": \"work\", \"work_move\": $(cat "$1/jui.wasm")}" > "$2"'
program tools/catalog/tests/gen_test.sh '[ -d "$1/conformance" ] && ! grep -q wrong core/a.c || { echo "gen_test: the table is old"; exit 1; }'
program conformance/run.sh 'mkdir -p buck-out/v2; "$BUCK2" build > /dev/null; pwd > "$SAID/ran"; cat "$2" > "$SAID/previous"; mkdir -p conformance/generated; touch conformance/generated/cases.c
cat core/new.c 2> /dev/null; [ ! -e core/new.c ] || { echo "NEW FAILURE (not in baseline) one/two: gone"; exit 1; }; echo "| **total** | 7 | 0 | 0 | 0 |"'
echo "open: 'scenarios/demo/till.jsonl'," > tools/work/pages.mjs
echo '{"targets": {"other": {"budgets": {"a": 1}}, "work": {"frame": 20, "budgets": {"work_move": 12}}}}' > budgets.json
echo 10.000 > core/a.c
touch core/tests/a_test.c docs/a.md scenarios/demo/{till,other}.jsonl platform/web/js/a.js platform/web/protocol/b.js conformance/baseline.txt
echo pin1 > conformance/a2ui.version
printf 'buck-out/\nconformance/generated/\n' > .gitignore
commit() { git add -A && git -c user.name=t -c user.email=t@t commit -qm "$1"; }
git init -q gate && echo gate > gate/g && (cd gate && echo /toolchains/prefetched/ > .git/info/exclude && commit gate)
git init -q . && git -c advice.addEmbeddedRepo=false add gate && commit base
export BUCK2="$work/buck2"
fail() { echo "factory_counts_test: $1" >&2; cat "$work/said" >&2; exit 1; }
judge() { # judge SCRIPT CODE LAST [COMMIT]: it ends with CODE and a last line that begins with LAST
  local code=0
  .github/factory/"$1".sh "${@:4}" > "$work/said" 2>&1 || code=$?
  [ "$code" = "$2" ] || fail "$1: exit $code, not $2"
  [[ "$(tail -n 1 "$work/said")" == "$3"* ]] || fail "$1: the last line does not begin with \"$3\""
}
within="counts: 1 numbers of work within budgets.json" over="counts: RED: the core does more work"
echo more >> docs/a.md; echo 1 >> core/tests/a_test.c; echo 1 >> scenarios/demo/other.jsonl
judge counts 0 "counts: nothing to count"
[ ! -e "$work/built" ] || fail "it builds though nothing changed that the core is made of"
echo 1 >> scenarios/demo/till.jsonl
judge counts 0 "$within"
[ "$(grep -c "^build $PWD/buck-out/counts/tree$" "$work/built")" = 1 ] && [ "$(grep -A 1 "^build $PWD/buck-out/counts/tree$" "$work/built" | tail -n 1)" = "kill $PWD/buck-out/counts/tree" ] || fail "the commit is not counted in a copy whose build server ends before the next count"
[ ! -e buck-out/counts/tree ] || fail "the copy stays"
[ "$(sort -u "$work"/homes.*_counts_tree)" = "$PWD/buck-out/counts/home" ] && [ "$(sort -u "$work/homes.${PWD//\//_}")" = "$HOME" ] || fail "the copy shares a build server with the tree, which its end would end"
git checkout -q scenarios/demo/till.jsonl
echo "# other" > .buckconfig
judge counts 0 "$within" # how it is built counts as a change
rm .buckconfig
echo 10.200 > core/a.c # just 2 %
judge counts 0 "$within"
[ "$(grep -c "^build $PWD/buck-out/counts/tree$" "$work/built")" = 1 ] || fail "the commit is counted twice"
echo 10.201 > core/a.c # under the budget of 12
judge counts 1 "$over"
grep -q '^budget: work work_move: 10.201 is over the budget 10.2$' "$work/said" || fail "the number is not named"
echo "work_move 10.5 a wish" > tools/budget/raises/1
judge counts 0 "$within"
rm tools/budget/raises/1
echo 12.500 > core/a.c && commit dearer
echo 12.501 > core/a.c # the budget holds whatever the commit had
judge counts 1 "$over"
judge counts 1 "$over" HEAD~1
echo broken > core/a.c
judge counts 1 "counts: RED: the work of this tree cannot be counted"
commit broken && echo 10.000 > core/a.c
judge counts 1 "counts: RED: the work of $(git rev-parse HEAD) cannot be counted"
judge counts 1 "counts: RED: none is no commit" none
# a new file, not yet known to git, counts as a change
git reset -q --hard HEAD~2 && echo 1 > core/other.c
judge counts 0 "$within"
rm core/other.c

ran="conformance: 7 cases pass, the baseline holds"
echo more >> docs/a.md
judge conformance 0 "conformance: nothing to judge"
echo 10.001 > core/a.c
judge conformance 0 "conformance: NOT run here, GitHub runs it"
mkdir -p "$work/a2ui/a2ui-pin0/conformance"
FACTORY_A2UI="$work/a2ui" judge conformance 0 "conformance: NOT run here, GitHub runs it" # another commit's files
[ ! -e "$work/ran" ] || fail "the suites ran without a2ui's files"
mkdir -p gate/toolchains/prefetched/jui-tools/a2ui-pin1/conformance
echo one/two > conformance/baseline.txt
judge conformance 0 "$ran"
[ "$(cat "$work/ran")" = "$PWD/buck-out/conformance/tree" ] && [ ! -e conformance/generated ] || fail "the suites do not run in a copy"
[ "$(sort -u "$work"/homes.*_conformance_tree)" = "$PWD/buck-out/conformance/home" ] && [ "$(tail -n 1 "$work/built")" = "kill $PWD/buck-out/conformance/tree" ] || fail "the suites share a build server"
[ ! -s "$work/previous" ] || fail "the baseline before the change is not the one of the commit"
echo new > core/new.c
judge conformance 1 "conformance: RED: conformance/run.sh, "
grep -q '^NEW FAILURE .* one/two' "$work/said" || fail "the case is not named"
rm core/new.c && echo wrong > core/a.c
judge conformance 1 "conformance: RED: tools/catalog/tests/gen_test.sh, "
echo "factory_counts_test: ok"
