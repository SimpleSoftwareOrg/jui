#!/usr/bin/env bash
# platform/web/tests/parts_test.sh: the parts of run.sh (LIVE_PART), which CI runs side by side, play together what a run without LIVE_PART
# plays, each line once; every scenario is in the nightly's WebGL2 pass, in the touch pass unless it is a page about the mouse, and in the
# mouse pass unless it is a touch page; ci.yml starts every part and every sweep once;
# and `ci green` is red unless the wait for the other jobs and the budgets say otherwise. It builds and starts nothing (JUI_WEB_LIST=1). Exit 0: all of it holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
ci="$root/.github/workflows/ci.yml"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail() { echo "parts_test: $*" >&2; exit 1; }
list() { env -u SCENARIOS -u JUI_WEB_STAGE_ONLY LIVE_PART="$1" JUI_WEB_LIST=1 JUI_WEB_CACHE="$work/cache" "$here/run.sh"; }

read -r -a parts <<< "$(sed -n 's/^parts="\(.*\)"$/\1/p' "$here/run.sh")"
[ "${#parts[@]}" -gt 1 ] || fail "run.sh names no parts"
list "" > "$work/full"
# one line for each scenario a player is given, in place of the lines that give them: the parts may deal them out otherwise
played() { awk '/scenario_live\.mjs/ { for (i = 1; i <= NF; i++) if ($i ~ /\.jsonl$/) print $2, $3, ($5 ~ /^LIVE_CLOCK=/ ? $5 : ""), $i; next } { print }'; }
: > "$work/union"
for part in "${parts[@]}"; do
  list "$part" > "$work/$part"
  [ -s "$work/$part" ] || fail "part $part runs nothing"
  cat "$work/$part" >> "$work/union"
done
diff <(played < "$work/full" | sed 's/chrome-profile-[a-z-]*[^ ]*//' | sort) <(played < "$work/union" | sed 's/chrome-profile-[a-z-]*[^ ]*//' | sort) > "$work/diff" \
  || { cat "$work/diff" >&2; fail "the parts do not add up to the full run (<: in no part, >: in more than one)"; }
list mouse > "$work/mouse"
list touch > "$work/touch"
# the pass by the clock of the test plays what the other does: each scenario by mouse and by touch
by_clock() { grep -F 'scenario_live.mjs' "$1" | played | sed 's/ LIVE_CLOCK=test / /; s/  */ /g; s/chrome-profile-[a-z-]*[^ ]*//' | sort; }
! grep -F 'scenario_live.mjs' "$work/own" | grep -v ' LIVE_CORE=recording LIVE_CLOCK=test ' > /dev/null || fail "the part own plays by another clock or another core"
diff <(by_clock "$work/live") <(by_clock "$work/own") > "$work/diff" || { cat "$work/diff" >&2; fail "the part own does not play what the part live does (<: not in own)"; }

grep -F 'scenario_live.mjs' "$work/mouse" | grep '^node LIVE_TOUCH= JUI_WEBGL= ' > "$work/pass-mouse" || fail "no mouse pass"
grep -F 'scenario_live.mjs' "$work/touch" | grep '^node LIVE_TOUCH=1 JUI_WEBGL= ' > "$work/pass-touch" || fail "no touch pass"
grep -F 'scenario_live.mjs' "$work/webgl" | grep '^node LIVE_TOUCH= JUI_WEBGL=1 ' > "$work/pass-webgl" || fail "no WebGL2 pass"
# The core of each pass (live/core_file.mjs): the ring is judged on WebGPU, WebGL2 has the core that most pages load.
for want in mouse:recording touch:recording webgl:plain; do
  file="$work/pass-${want%:*}"
  ! grep -v " LIVE_CORE=${want#*:} " "$file" > /dev/null || fail "the ${want%:*} pass does not play the ${want#*:} core"
done
LIVE_ALL=1 LIVE_CORE=plain list mouse > "$work/plain"
! grep -v "^node LIVE_TOUCH= JUI_WEBGL= LIVE_CORE=plain " "$work/plain" > /dev/null || fail "the nightly's WebGPU pass is not on the plain core"
# a list is searched in a file: `... | grep -q` under pipefail is red by chance, when grep ends before the writer does
tr ' ' '\n' < "$work/plain" > "$work/tokens-plain"
while IFS= read -r path; do
  grep -qxF "$path" "$work/tokens-plain" || fail "${path#"$root"/} is not in the nightly's WebGPU pass on the plain core"
done < <(find "$root/scenarios" -name '*.jsonl')
for gallery in "LIVE_CORE=plain" "LIVE_CORE=recording" "JUI_WEBGL=1 LIVE_CORE=plain" "JUI_WEBGL=1 LIVE_CORE=recording"; do
  grep -F "$gallery " "$work/full" | grep -F core_test.mjs | grep "demo/gallery" > /dev/null || fail "the gallery is not played with $gallery"
done
[ "$(grep -F trouble_test.mjs "$work/full" | grep -c ' LIVE_CORE=plain ')" = 1 ] || fail "trouble_test.mjs does not play the plain core once"
grep -q 'LIVE_CORE: plain' "$root/.github/workflows/nightly.yml" || fail "nightly.yml plays no WebGPU pass on the plain core"
for pass in mouse touch webgl; do
  tr ' ' '\n' < "$work/pass-$pass" > "$work/tokens-$pass"
done
# Each scenario with where the player would run it, read from its header as the player reads it (scenario_live.mjs, live/run.mjs).
find "$root/scenarios" -name '*.jsonl' | node --input-type=module -e '
  import { readFileSync } from "node:fs";
  for (const path of readFileSync(0, "utf8").split("\n").filter(Boolean)) {
    const lines = readFileSync(path, "utf8").split("\n").filter((line) => line.startsWith("{"));
    const header = lines.map((line) => JSON.parse(line)).find((value) => value.scenario)?.scenario ?? {};
    const finger = header.pointer === "touch" || header.device === "phone";
    const mouse = header.pointer === "mouse";
    console.log(`${finger && mouse ? "neither" : finger ? "finger" : mouse ? "mouse" : "both"} ${path}`);
  }' > "$work/runs"
while read -r how path; do
  [ "$how" != neither ] || fail "${path#"$root"/} is a phone's page of the mouse: no pass plays it"
  if [ "$how" = mouse ]; then
    ! grep -qxF "$path" "$work/tokens-touch" || fail "${path#"$root"/} is a page of the mouse and in the touch pass"
  else grep -qxF "$path" "$work/tokens-touch" || fail "${path#"$root"/} is not in the touch pass"; fi
  if [ "$how" = finger ]; then
    ! grep -qxF "$path" "$work/tokens-mouse" || fail "${path#"$root"/} is a touch page and in the mouse pass too: it would play twice"
  else grep -qxF "$path" "$work/tokens-mouse" || fail "${path#"$root"/} is not in the mouse pass"; fi
done < "$work/runs"
# WebGL2: every package scenario on a pull request, everything in the nightly, which nightly.yml starts.
for path in "$root"/scenarios/packages/*.jsonl; do
  grep -qxF "$path" "$work/tokens-webgl" || fail "${path#"$root"/} is not in the webgl pass"
done
LIVE_ALL=1 list webgl | tr ' ' '\n' > "$work/tokens-all"
while IFS= read -r path; do
  grep -qxF "$path" "$work/tokens-all" || fail "${path#"$root"/} is not in the webgl pass of the nightly"
done < <(find "$root/scenarios" -name '*.jsonl')
grep -q 'LIVE_ALL: "1"' "$root/.github/workflows/nightly.yml" || fail "nightly.yml plays no WebGL2 pass over all scenarios"

# The shards that ci.yml starts play a live pass's scenarios together, each once.
read -r webgl_count own_count count <<< "$(sed -n "s/^ *LIVE_SHARD: \${{ matrix.shard }}\/\${{ matrix.part == 'webgl' \&\& \([0-9]\) || matrix.part == 'own' \&\& \([0-9]\) || \([0-9]\) }}$/\1 \2 \3/p" "$ci")"
[ -n "$count" ] && [ "$webgl_count" -le "$count" ] && [ "$own_count" -le "$count" ] || fail "ci.yml sets no LIVE_SHARD with a count for webgl, one for own and one for the other passes"
[ "$(sed -n 's/^ *shard: \[\(.*\)\]$/\1/p' "$ci" | tr -d ',')" = "$(seq -s ' ' "$count")" ] || fail "ci.yml starts other shards than 1 to $count"
# every shard the matrix has beyond the count of webgl and of own is left out for it, and no other
[ "$(sed -n 's/^ *- { part: \([a-z]*\), shard: \([0-9]\) }$/\1 \2/p' "$ci")" = "$(for ((k = webgl_count + 1; k <= count; k++)); do echo "webgl $k"; done; for ((k = own_count + 1; k <= count; k++)); do echo "own $k"; done)" ] \
  || fail "ci.yml does not exclude exactly the shards of webgl above $webgl_count and of own above $own_count"
scenarios() { played | grep '\.jsonl$' | sed 's/chrome-profile-[a-z-]*[^ ]*//' | sort; }
for pass in live mouse touch webgl own; do
  of="$count"
  [ "$pass" != webgl ] || of="$webgl_count"
  [ "$pass" != own ] || of="$own_count"
  for shard in $(seq "$of"); do LIVE_SHARD="$shard/$of" list "$pass" | scenarios; done | sort > "$work/shards-$pass"
  scenarios < "$work/$pass" | diff - "$work/shards-$pass" > "$work/diff" \
    || { cat "$work/diff" >&2; fail "the shards of $pass do not add up to it (<: in no shard, >: in more than one)"; }
done

# The sweeps of job scenarios, each once: the jobs `checks` share them.
for sweep in tools/scenario/{run,variants,changed_variants}.sh tools/scenario/tests/self_test.sh tools/scenario/explore/{reach,hover,motion,smooth,twins,settings,editors,swipe,gestures,cut,finger,roots,nest,press,both,limits,fixed,many,rows,turn,over}.mjs; do
  [ "$(grep -v '^ *#' "$ci" | grep -cE "(^| )(node )?$sweep( |$)")" = 1 ] || fail "ci.yml does not run $sweep exactly once"
done

# A step for a check that the matrix does not start never runs, and a check without a step is a job that does nothing.
checks="$(sed -n 's/^ *checks: \[\(.*\)\]$/\1/p' "$ci" | tr ', ' '\n\n' | grep . | sort)"
[ "$(sed -n "s/^ *if: matrix\.checks == '\([a-z]*\)'$/\1/p" "$ci" | sort -u)" = "$checks" ] || fail "the steps of job scenarios are not those of its checks: $(echo $checks)"

started="$( { sed -n 's/^ *part: \[\(.*\)\]$/\1/p' "$ci" | tr ', ' '\n\n'; sed -n 's/^ *tests: \[\(.*\)\]$/\1/p' "$ci" | tr ', ' '\n\n'; } | grep . | sort)"
[ "$started" = "$(printf '%s\n' "${parts[@]}" | sort)" ] || fail "ci.yml starts the parts '$(echo $started)', run.sh has '${parts[*]}'"

# `ci green` is the required check. tools/ci/green.sh waits for the other jobs and judges them (tools/ci/tests/green_test.sh, which also
# holds its job names to ci.yml); here: the job runs it, and its last step runs whatever happened before and is red without its yes.
last="$(sed -n '/^  ci-green:$/,$ p' "$ci")"
grep -qx '    name: ci green' <<< "$last" || fail "the job ci-green is not named 'ci green'"
grep -qx '    needs: \[reuse, gate\]' <<< "$last" || fail "ci green does not begin after gate"
grep -A5 'name: Wait for every other job' <<< "$last" | grep -x '        run: tools/ci/green.sh' > /dev/null || fail "ci green does not run tools/ci/green.sh"
! grep -q 'continue-on-error' <<< "$last" || fail "a step of ci green may fail without failing it"
grep -A1 'name: Every job succeeded' <<< "$last" | grep -x '        if: always()' > /dev/null || fail "the verdict step of ci green does not always run"
grep -qxF '          OK: ${{ steps.wait.outputs.ok }}' <<< "$last" || fail "the verdict of ci green does not read the wait's answer"
verdict="$(sed -n '/name: Every job succeeded/,$ { /^        run: |$/,$ s/^          //p }' <<< "$last")"
[ -n "$verdict" ] || fail "parts_test does not find the verdict of ci green"
# green OK REUSED BUDGETS: the step itself, as the job runs it.
green() { OK="$1" REUSED="$2" BUDGETS="$3" bash -euo pipefail -c "$verdict" > /dev/null 2>&1; }
green true "" success || fail "ci green is red when every job succeeded and the budgets held"
for ok in false ""; do
  ! green "$ok" "" success || fail "ci green is green when the wait said '$ok'"
  ! green "$ok" 7 skipped || fail "ci green is green on a reused run when the wait said '$ok'"
done
for outcome in failure skipped ""; do
  ! green true "" "$outcome" || fail "ci green is green with the budgets '$outcome'"
done
green true 7 skipped || fail "ci green is red on a reused run"
# live_seconds.tsv: what the shards are dealt out by.
while IFS=$'\t' read -r scenario seconds more; do
  [ -f "$root/scenarios/$scenario.jsonl" ] || fail "live_seconds.tsv: no scenarios/$scenario.jsonl"
  [[ "$seconds" =~ ^[0-9]+$ ]] && [ -z "$more" ] || fail "live_seconds.tsv: $scenario: two fields, the second whole seconds"
done < <(tail -n +2 "$here/live_seconds.tsv")
echo "parts_test: ${#parts[@]} parts play the $(wc -l < "$work/full") commands of the full run, each once"
