#!/usr/bin/env bash
# .github/factory/check.sh [BASE]: a part of what the hosted jobs judge beyond gate_job.sh and build.sh, picked by the files that differ from
# BASE (default HEAD), new files included:
#   - every scenario, after a change in a folder the scenarios draw with; otherwise the added and changed ones;
#   - every relation of the added and changed scenarios (tools/scenario/changed_variants.sh);
#   - every step of the added and changed scenarios, as the browser's player will read it, without a browser (platform/web/tests/live/early.mjs);
#   - the added and changed scenarios in a real Chrome, by mouse and by touch, as the hosted jobs `web live` play them (.github/factory/live.sh); what
#     had no time left there, or all of them where Chrome does not start, is named as NOT PLAYED, also in the last line;
#   - the sweeps of the hosted jobs that take scenario files (tools/scenario/explore, `sweeps` below), on the added and changed ones alone,
#     each file by itself: one that does not end in time (FILE_WITHIN seconds, 60) is red. What was not begun when SWEEPS_WITHIN seconds (300)
#     were over is named as NOT PLAYED, also in the last line;
#   - two short sweeps of the hosted jobs that take no scenario file (`whole` below), over all their pages, after a change in any folder named
#     so far. Not here, for they are longer: hover, motion, settings, editors, gestures, roots and large; nor the other browser
#     tests and those that need Vulkan: platform/web/tests/run.sh and render/tests/frames.sh;
#   - the self test of the scenario tools, after a change in scenarios/, catalogs/, protocol/ or tools/scenario/;
#   - the sizes of the core and of each package whose code changed, against budgets.json.
# One line for each check with its exit status and last words, then of each red one its first FAIL lines (else its first errors), before them the red
# steps of the self test, and its end without the `ok` lines. Exit 0: all green; 1: a check is red.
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
played=() # the added and changed scenarios, as they are named on the disk
chrome="" # not empty: changed scenarios that were not played in Chrome
missed=() # by the number of the scenario in `played`: the sweeps that had no time left
# The self test and limits.mjs write no FAIL lines: the names of what broke off and what it said, which would else be lost where only FAIL lines are kept.
first_errors() { grep -aE '^[A-Za-z]*Error\b|^(self_test|nothing_lost|advice_works|refusal_says): ' "$work/said" | grep -avE '^(self_test: (ran|ok)|[a-z_]+: judged [0-9]+ )' | head -n 5 | sed 's/^/FAIL /'; }
# What a red self test says at its end about itself: which steps are red, then each with its reason. The FAIL lines before that may be of scenarios that
# have to fail there.
red_steps() {
  grep -aqE '^self_test: RED: ' "$work/said" || return 0
  { tail -n 1 "$work/said"; sed -n '/^self_test: ran /,$p' "$work/said" | sed '1d;$d'; } | grep -a '^self_test: ' | head -n 11 | sed 's/^/FAIL /'
}
check() { # check NAME COMMAND...
  local name="$1" code=0
  shift
  "$@" < /dev/null > "$work/said" 2>&1 || code=$?
  count=$((count + 1))
  echo "$name: exit $code | $(tail -n 1 "$work/said" | cut -c 1-200)"
  [ "$code" = 0 ] || { red+=("$name"); { red_steps; grep -a '^FAIL ' "$work/said" | head -n 10 || first_errors; sed '/^ok   /d' "$work/said" | tail -n 25; } | cut -c 1-300 | sed 's/^/    /'; }
}
# The sweeps that a job of ci.yml plays and that take scenario files, each with the scenarios that the job looks at: `every` and `default` are the
# lists of swipe.mjs and reach.mjs without the pages that open like an earlier one, `all` leaves none out.
sweeps=(smooth:every both:all press:every reach:default twins:default swipe:every cut:every finger:every nest:every many:all rows:default turn:every over:every)
whole=(limits fixed) # with the words that the hosted job gives them: none
sweep_lists() { # the numbers of the changed scenarios of each list, one a line, in $work/every, $work/default and $work/all: a name may hold anything
  printf '%s\0' "${played[@]}" > "$work/names"
  node --input-type=module - "$work" > "$work/said" 2>&1 <<'JS'
import { readFileSync, writeFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

const [root, work] = [process.cwd(), process.argv[2]];
const load = (name) => import(pathToFileURL(`${root}/tools/scenario/explore/${name}.mjs`).href);
const [{ everyOpening }, { defaultScenarios }] = [await load('swipe'), await load('reach')];
const changed = readFileSync(`${work}/names`, 'utf8').split('\0').slice(0, -1);
const lists = { all: changed, every: everyOpening(root, 'ant-light-touch'), default: defaultScenarios(root) };
for (const [name, files] of Object.entries(lists)) {
  const held = new Set(files.map((file) => file.replace(`${root}/`, '')));
  writeFileSync(`${work}/${name}`, changed.map((file, number) => (held.has(file) ? `${number}\n` : '')).join(''));
}
JS
}
shown() { echo "${1//[[:cntrl:]]/?}"; } # a file's name in one line
play() { # play SECONDS SAID COMMAND...: what it says goes to SAID and how it ended to SAID.code, 124 when its time was used up
  local within="$1" said="$2" code=0 began=$SECONDS
  shift 2
  OUT="$said.out" timeout -k 5 "$within" "$@" < /dev/null > "$said" 2>&1 || code=$?
  [ "$code" != 137 ] || [ "$((SECONDS - began))" -lt "$within" ] || code=124
  echo "$code" > "$said.code"
}
# A sweep over every page is red when it met nothing to judge at all; a few pages may well have nothing to swipe or no cut text, so here that is
# told, and red is a finding or a sweep that broke off. Only the sweep's own summary says it, the last line (finger.mjs and nest.mjs may tell
# after it what they did not judge), and only when no line is a finding: a finding's text or a file's name can hold the same words.
nothing_judged() { # nothing_judged SAID
  ! grep -qaE '^"?(FAIL |scenarios/)' "$1" &&
    tail -n 2 "$1" | sed -E '2{/^finger_(reaches: not judged:|leaves: longer than) /d}' | tail -n 1 |
    grep -qaE '^[a-z_ ]+: .*[;,] 0 fail(, known [a-z0-9 ()#]+)?, [0-9.]+ s$'
}
told() { # told NAME CODE SAID [FILE]: a red sweep with its findings and the command, in `words`, that plays it again
  [[ " ${red[*]} " == *" $1.mjs "* ]] || red+=("$1.mjs")
  echo "$1.mjs on changed scenarios: exit $2 | $(tail -n 1 "$3" | cut -c 1-120)"
  { grep -aE '^(FAIL |scenarios/|nothing_jumps: [^ ]*/)' "$3" | head -n 10 || tail -n 10 "$3"; } | sed -E 's/^(FAIL )?/    FAIL /' | cut -c 1-300
  echo "    again: ${words[*]}${4:+ $(printf '%q' "$4")}"
}
# rows.mjs tries every component of a named page, the hosted job each type on its first pages only, and some pages of today are red when they are
# named: so a red one is judged again as the job does it, over the pages that it picks. That run clears the file or is the red one; when it
# comes to no end, the file stays red.
rows_stays_red() { # rows_stays_red SAID FILE
  local job="$work/sweeps/rows.job" left=$((sweeps_end - SECONDS))
  if [ -z "$rows_again" ]; then
    play "$((left > file_within ? left : file_within))" "$job" "${words[@]}"
    rows_again="$(cat "$job.code")"
    [ "$rows_again" != 1 ] || told rows 1 "$job"
  fi
  [ "$rows_again" != 0 ] && [ "$rows_again" != 1 ] || return 1
  printf '\nFAIL %s: red, and the run over the pages of the job, which decides, ended with %s\n' "$(shown "$2")" "$rows_again" >> "$1"
}
sweep() { # sweep NAME NUMBER...: those of `played`, side by side, with the words that ci.yml of the base gives the sweep
  local name="$1" number code call said words
  shift
  call="$(grep -oE "node tools/scenario/explore/$name\.mjs [^|>]*2>" "$work/ci.yml" | head -n 1)"
  read -ra words <<< "$(sed -E 's/ 2>$//; s/ --since "[^"]*"//' <<< "$call")"
  if [ -z "$call" ]; then
    echo "ci.yml does not call $name.mjs" > "$work/said"
    told "$name" 2 "$work/said"
    return
  fi
  if [ "$SECONDS" -ge "$sweeps_end" ]; then
    for number; do missed[number]+=" $name"; done
    return
  fi
  for number; do play "$file_within" "$work/sweeps/$name.$number" "${words[@]}" "${played[number]}" & done
  wait
  for number; do
    said="$work/sweeps/$name.$number"
    code="$(cat "$said.code")"
    case "$code" in
      0) continue ;;
      1) ! nothing_judged "$said" || { idle+=("$name"); continue; } ;;
      124) printf '\nFAIL %s: does not end within %s s\n' "$(shown "${played[number]}")" "$file_within" >> "$said" ;;
    esac
    [ "$name" != rows ] || [ "$code" = 124 ] || rows_stays_red "$said" "${played[number]}" || continue
    told "$name" "$code" "$said" "${played[number]}"
  done
}
play_sweeps() {
  local at each number some before=${#red[@]} idle=() rows_again="" file_within="${FILE_WITHIN:-60}"
  local sweeps_end=$((SECONDS + ${SWEEPS_WITHIN:-300}))
  count=$((count + 1))
  mkdir "$work/sweeps"
  mapfile -d '' -t played < <(git diff -z --name-only --diff-filter=AMR "$base" -- 'scenarios/*.jsonl')
  if ! git show "$base:.github/workflows/ci.yml" > "$work/ci.yml" || ! sweep_lists; then
    red+=("sweeps of changed scenarios")
    echo "sweeps of changed scenarios: exit 2 | which sweep takes which scenario cannot be told"
    tail -n 10 "$work/said" | cut -c 1-300 | sed 's/^/    /'
    return
  fi
  # eight files at a time through every sweep: when the time ends, the first ones have been through all of them
  for ((at = 0; at < ${#played[@]}; at += 8)); do
    for each in "${sweeps[@]}"; do
      mapfile -t some < <(seq "$at" "$((at + 7))" | grep -xFf "$work/${each#*:}")
      [ "${#some[@]}" = 0 ] || sweep "${each%:*}" "${some[@]}"
    done
  done
  [ "${#red[@]}" != "$before" ] || echo "sweeps of changed scenarios: exit 0 | ${#sweeps[@]} sweeps on ${#played[@]} scenarios${missed[*]:+, NOT ALL PLAYED}"
  [ "${#idle[@]}" = 0 ] || echo "    nothing to judge there for $(printf '%s\n' "${idle[@]}" | sort -u | paste -sd ' ')"
  for number in "${!played[@]}"; do
    grep -qx "$number" "$work/every" || echo "    opens like an earlier page, so most hosted sweeps leave it out too: $(shown "${played[number]}")"
  done
  for number in "${!missed[@]}"; do echo "    NOT PLAYED, no time left: $(shown "${played[number]}"):${missed[number]}"; done
}
play_in_chrome() {
  local code=0 name="changed scenarios in Chrome" files
  count=$((count + 1))
  mapfile -d '' -t files < <(git diff -z --name-only --diff-filter=AMR "$base" -- 'scenarios/*.jsonl')
  env -u GIT_INDEX_FILE .github/factory/live.sh "${files[@]}" < /dev/null > "$work/said" 2>&1 || code=$?
  ! grep -qa '^NOT PLAYED' "$work/said" || chrome="${#files[@]} scenarios not all played in Chrome"
  [ "$code" != 3 ] || [ -z "$chrome" ] || code=0 # it says of itself that nothing was red
  echo "$name: exit $code | $(tail -n 1 "$work/said" | cut -c 1-200)${chrome:+, NOT ALL PLAYED}"
  sed '$d' "$work/said" | tail -n 14 | cut -c 1-2100 | sed 's/^/    /'
  [ "$code" = 0 ] || { red+=("$name"); echo "    again: .github/factory/live.sh$(printf ' %q' "${files[@]}")"; }
}
size() { # size TARGET: measured, every number within its limit
  tools/budget/measure.sh "$1" "$work/size.json" > /dev/null || return 1
  tools/budget/early.sh "$work/size.json" || return 1
  jq --slurpfile limits budgets.json -r '. as $size | $limits[0].targets as $all | $all[$size.target].budgets
    | to_entries | map("\(.key) \($size[.key]) of \(.value)") | join(", ")' "$work/size.json"
}
core_size() { # the core as it ships is the recording one less what recording adds: that number has its own limit, under the target wasm32
  size wasm32_recording || return 1
  jq -L tools/budget --slurpfile limits budgets.json -r 'include "tolerance"; (.gz_bytes - .over_gz_bytes) as $core | $limits[0].targets.wasm32.budgets.gz_bytes as $most
    | "gz_bytes \($core) of \($most)", (if $core > allowed("gz_bytes"; $most) then "over the limit\n" | halt_error(1) else empty end)' "$work/size.json"
}

drawn='core/|packages/|catalogs/|records/|theme/|render/|text/|icons/|protocol/|demo/|tools/(fonts|looks|scenario)/'
if touches "scenarios/|platform/web/js/text_input\.js|$drawn"; then
  # before anything is built
  [ -z "$(git diff --name-only --diff-filter=d "$base" -- 'scenarios/*.jsonl')" ] || check "steps in a browser" node platform/web/tests/live/early.mjs . "$base"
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
  [ "${#scenarios[@]}" = 0 ] || { play_in_chrome; play_sweeps; }
  for each in "${whole[@]}"; do check "$each.mjs" env OUT="$work/whole/$each" node "tools/scenario/explore/$each.mjs"; done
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

unplayed="${missed[*]:+${#missed[@]} scenarios missed a sweep}"
unplayed="$unplayed${chrome:+${unplayed:+, }$chrome}"
unplayed="${unplayed:+NOT ALL PLAYED: $unplayed}"
if [ "${#red[@]}" -gt 0 ]; then
  printf -v names '%s, ' "${red[@]}"
  echo "CHECKS RED: ${names%, }${unplayed:+, and $unplayed}"
  exit 1
fi
echo "CHECKS GREEN: $count${unplayed:+, but $unplayed}"
