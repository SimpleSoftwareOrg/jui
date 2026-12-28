#!/usr/bin/env bash
# .github/factory/check.sh [BASE]: a part of what the hosted jobs judge beyond gate_job.sh and build.sh, picked by the files that differ from
# BASE (default HEAD), new files included:
#   - every scenario, after a change in a folder the scenarios draw with; otherwise the added and changed ones;
#   - every relation of the added and changed scenarios (tools/scenario/changed_variants.sh);
#   - the sweeps of the hosted jobs that take scenario files (tools/scenario/explore, `sweeps` below), on the added and changed ones alone. What
#     has no time left (SWEEPS_WITHIN seconds, 300) is named as NOT PLAYED, also in the last line. Not here, for they take no scenario file:
#     hover, motion, settings, editors, gestures, roots, large, limits and fixed; nor what needs a browser or Vulkan: platform/web/tests/run.sh
#     and render/tests/frames.sh;
#   - the self test of the scenario tools, after a change in scenarios/, catalogs/, protocol/ or tools/scenario/;
#   - the sizes of the core and of each package whose code changed, against budgets.json.
# One line for each check with its exit status and last words, then of each red one its first FAIL lines (else its first errors) and its end without the `ok` lines. Exit 0: all green; 1: a check is red.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
unset UPDATE TOLERANCE # it compares, it never writes a golden
jq -e .targets budgets.json > /dev/null || { echo "CHECKS RED: budgets.json cannot be read"; exit 1; }
base="${1:-HEAD}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
# an index of its own, so that new files count and the caller's index stays as it is; its entries have no times and sizes, so git reads each
# file: a copy is younger than a file of the same second and size, and git would take that file for unchanged
# A file that the clone leaves out (skip-worktree) stays left out; one that is there is read, whatever its flags say.
left_out() {
  git ls-files -z -t | sed -z -n 's/^S //p' | while IFS= read -r -d '' path; do [ -e "$path" ] || [ -L "$path" ] || printf '%s\0' "$path"; done
}
if ! git ls-files -z --stage | GIT_INDEX_FILE="$work/index" git -c core.ignoreStat=false update-index -z --index-info \
  || ! left_out | GIT_INDEX_FILE="$work/index" git -c core.ignoreStat=false update-index -z --skip-worktree --stdin; then
  echo "CHECKS RED: git's index cannot be read"
  exit 1
fi
export GIT_INDEX_FILE="$work/index"
git -c core.ignoreStat=false add --intent-to-add . || exit 1
git -c core.quotePath=false diff -z --no-renames --name-only "$base" | tr '\n\0' '?\n' > "$work/changed" || exit 1
[ -s "$work/changed" ] || { echo "CHECKS RED: no file differs from $base; give the commit your change began from"; exit 1; }
echo "$(wc -l < "$work/changed") files differ from $base ($(git rev-parse --short "$base"))"
touches() { grep -qE "^($1)" "$work/changed"; }
red=()
count=0
unplayed=()
# The self test writes no FAIL lines: the names of what broke off and what it said, which would else be lost where only FAIL lines are kept.
first_errors() { grep -aE '^[A-Za-z]*Error\b|^self_test: ' "$work/said" | grep -avE '^self_test: (ran|ok)' | head -n 5 | sed 's/^/FAIL /'; }
check() { # check NAME COMMAND...
  local name="$1" code=0
  shift
  "$@" < /dev/null > "$work/said" 2>&1 || code=$?
  count=$((count + 1))
  echo "$name: exit $code | $(tail -n 1 "$work/said" | cut -c 1-200)"
  [ "$code" = 0 ] || { red+=("$name"); { grep -a '^FAIL ' "$work/said" | head -n 10 || first_errors; sed '/^ok   /d' "$work/said" | tail -n 25; } | cut -c 1-300 | sed 's/^/    /'; }
}
# The sweeps that a job of ci.yml plays and that take scenario files, each with the scenarios that the job looks at: `every` and `default` are the
# lists of swipe.mjs and reach.mjs without the pages that open like an earlier one, `all` leaves none out.
sweeps=(smooth:every both:all press:every reach:default twins:default swipe:every cut:every finger:every nest:every many:all rows:default turn:every over:every)
sweep_lists() { # the changed scenarios of each list, one a line, in $work/every, $work/default and $work/all
  printf '%s\n' "${scenarios[@]}" > "$work/all"
  node --input-type=module - "$work" > "$work/said" 2>&1 <<'JS'
import { readFileSync, writeFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

const [root, work] = [process.cwd(), process.argv[2]];
const load = (name) => import(pathToFileURL(`${root}/tools/scenario/explore/${name}.mjs`).href);
const [{ everyOpening }, { defaultScenarios }] = [await load('swipe'), await load('reach')];
const changed = readFileSync(`${work}/all`, 'utf8').split('\n').filter(Boolean);
const lists = { every: everyOpening(root, 'ant-light-touch'), default: defaultScenarios(root) };
for (const [name, files] of Object.entries(lists)) {
  const held = new Set(files.map((file) => file.replace(`${root}/`, '')));
  writeFileSync(`${work}/${name}`, changed.filter((file) => held.has(file)).map((file) => `${file}\n`).join(''));
}
JS
}
# sweep NAME FILE...: with the words that ci.yml of the base gives it. A sweep over every page is red when it met nothing to judge at all; a
# few pages may well have nothing to swipe or no cut text, so here that is told, and red is a finding or a sweep that broke off.
sweep() {
  local name="$1" code=0 call words
  shift
  call="$(grep -oE "node tools/scenario/explore/$name\.mjs [^|>]*2>" "$work/ci.yml" | head -n 1)"
  read -ra words <<< "$(sed -E 's/ 2>$//; s/ --since "[^"]*"//' <<< "$call")"
  if [ -z "$call" ]; then
    echo "ci.yml does not call $name.mjs" > "$work/said"
    code=2
  elif [ "$SECONDS" -lt "$sweeps_end" ]; then
    OUT="$work/sweeps/$name" timeout -k 5 "$((sweeps_end - SECONDS))" "${words[@]}" "$@" < /dev/null > "$work/said" 2>&1 || code=$?
  else
    code=124
  fi
  case "$code" in
    0) ;;
    1) ! tail -n 2 "$work/said" | grep -qE '; 0 fail(,|$)' || { idle+=("$name"); return; } ;;
    124 | 137) [ "$SECONDS" -lt "$sweeps_end" ] || { mapfile -t -O "${#unplayed[@]}" unplayed < <(printf "%s $name\n" "${@:-every-page}"); return; } ;;
  esac
  [ "$code" != 0 ] || return 0
  # rows.mjs tries every component of a named page, the hosted job each type on its first pages only, and some pages of today are red when they
  # are named: so a red one is judged again as the job does it, over the pages that it picks
  if [ "$name" = rows ] && [ "$#" -gt 0 ]; then
    [ "$rows_again" = 1 ] || { rows_again=1; sweep rows; }
    return
  fi
  [[ " ${red[*]} " == *" $name.mjs "* ]] || red+=("$name.mjs")
  echo "$name.mjs on changed scenarios: exit $code | $(tail -n 1 "$work/said" | cut -c 1-120)"
  { grep -aE '^(FAIL |scenarios/|nothing_jumps: [^ ]*/)' "$work/said" | head -n 10 || tail -n 10 "$work/said"; } | sed -E 's/^(FAIL )?/    FAIL /' | cut -c 1-300
  echo "    again: ${words[*]}${*:+ $*}"
}
play_sweeps() {
  local at each some before=${#red[@]} idle=() rows_again=0
  local sweeps_end=$((SECONDS + ${SWEEPS_WITHIN:-300}))
  count=$((count + 1))
  if ! git show "$base:.github/workflows/ci.yml" > "$work/ci.yml" || ! sweep_lists; then
    red+=("sweeps of changed scenarios")
    echo "sweeps of changed scenarios: exit 2 | which sweep takes which scenario cannot be told"
    tail -n 10 "$work/said" | cut -c 1-300 | sed 's/^/    /'
    return
  fi
  # eight files at a time through every sweep: when the time ends, the first ones have been through all of them
  for ((at = 0; at < ${#scenarios[@]}; at += 8)); do
    for each in "${sweeps[@]}"; do
      mapfile -t some < <(printf '%s\n' "${scenarios[@]:at:8}" | grep -xFf "$work/${each#*:}")
      [ "${#some[@]}" = 0 ] || sweep "${each%:*}" "${some[@]}"
    done
  done
  [ "${#red[@]}" != "$before" ] || echo "sweeps of changed scenarios: exit 0 | ${#sweeps[@]} sweeps on ${#scenarios[@]} scenarios${unplayed[*]:+, NOT ALL PLAYED}"
  [ "${#idle[@]}" = 0 ] || echo "    nothing to judge there for $(printf '%s\n' "${idle[@]}" | sort -u | paste -sd ' ')"
  printf '%s\n' "${scenarios[@]}" | grep -vxFf "$work/every" | sed 's/^/    opens like an earlier page, so most hosted sweeps leave it out too: /'
  [ "${#unplayed[@]}" = 0 ] || printf '%s\n' "${unplayed[@]}" | awk '{ missed[$1] = missed[$1] " " $2 } END { for (file in missed) print "    NOT PLAYED, no time left: " file ":" missed[file] }' | sort
}
size() { # size TARGET: measured, every number within its limit
  tools/budget/measure.sh "$1" "$work/size.json" > /dev/null || return 1
  tools/budget/early.sh "$work/size.json" || return 1
  jq --slurpfile limits budgets.json -r '. as $size | $limits[0].targets as $all | $all[$size.target].budgets
    | to_entries | map("\(.key) \($size[.key]) of \(.value)") | join(", ")' "$work/size.json"
}
core_size() { # the core as it ships is the recording one less what recording adds: that number has its own limit, under the target wasm32
  size wasm32_recording || return 1
  jq --slurpfile limits budgets.json -r '(.gz_bytes - .over_gz_bytes) as $core | $limits[0].targets.wasm32.budgets.gz_bytes as $most
    | "gz_bytes \($core) of \($most)", (if $core > $most then "over the limit\n" | halt_error(1) else empty end)' "$work/size.json"
}

drawn='core/|packages/|catalogs/|records/|theme/|render/|text/|icons/|protocol/|demo/|tools/(fonts|looks|scenario)/'
if touches "scenarios/|platform/web/js/text_input\.js|$drawn"; then
  RUNNER="$("${BUCK2:-gate/tools/buck2}" build --config-file .github/ci/local.buckconfig --show-full-output \
    --target-platforms toolchains//:linux_release //tools/scenario:runner 2> "$work/said" | awk '{ print $2 }')"
  [ -x "$RUNNER" ] || { tail -n 25 "$work/said"; echo "CHECKS RED: the scenario runner does not build"; exit 1; }
  export RUNNER
  mapfile -t scenarios < <(git diff --name-only --diff-filter=AMR "$base" -- 'scenarios/*.jsonl')
  if touches "$drawn|scenarios/.*/goldens/" || [ -n "$(git diff --no-renames --name-only --diff-filter=D "$base" -- scenarios)" ]; then
    check "all scenarios" tools/scenario/run.sh
  elif [ "${#scenarios[@]}" -gt 0 ]; then
    check "changed scenarios" tools/scenario/run.sh "${scenarios[@]}"
  fi
  check "relations of changed scenarios" tools/scenario/changed_variants.sh "$base"
  [ "${#scenarios[@]}" = 0 ] || play_sweeps
  ! touches 'scenarios/|catalogs/|protocol/|tools/scenario/' || check "self test of the scenario tools" env -u GIT_INDEX_FILE tools/scenario/tests/self_test.sh
fi
! touches 'core/|catalogs/core/|records/|render/|text/|theme/|icons/|platform/web/host/' || check "size of the core" core_size
{
  sed -nE 's#^(packages|catalogs)/([^/]+)/.*#package_\2#p' "$work/changed" | grep -vxE 'package_(core|shared)'
  ! touches 'core/regex/' || echo package_regex
  ! touches 'packages/shared/' || printf 'package_%s\n' code mark track work
} | sort -u > "$work/packages"
while read -r target; do
  if jq -e --arg target "$target" '.targets | has($target)' budgets.json > /dev/null; then
    check "size of $target" size "$target"
  else
    echo "size of $target: no limit in budgets.json, not measured"
  fi
done < "$work/packages"

if [ "${#red[@]}" -gt 0 ]; then
  printf -v names '%s, ' "${red[@]}"
  echo "CHECKS RED: ${names%, }"
  exit 1
fi
echo "CHECKS GREEN: $count${unplayed[*]:+, but NOT ALL PLAYED: $(printf '%s\n' "${unplayed[@]% *}" | sort -u | wc -l) scenarios missed a sweep}"
