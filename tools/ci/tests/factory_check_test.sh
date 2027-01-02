#!/usr/bin/env bash
# tools/ci/tests/factory_check_test.sh: .github/factory/check.sh names the scenario that failed, also when it is followed by hundreds of `ok`
# lines, and a red check makes the script red; an added scenario goes through the sweeps of the hosted jobs, and what they had no time for is
# never called green without saying so, nor is one that no Chrome played; the short sweeps over all pages play at each change of what is drawn, and
# each sweep of ci.yml is played or named as left out. A small repository with stand-ins for the runner and the scenario tools; nothing is built.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/repo/tools/scenario/explore" "$work/repo/.github/factory" "$work/repo/demo"
cd "$work/repo"
cp "$root/.github/factory/check.sh" .github/factory/
echo '{"targets":{}}' > budgets.json
echo before > demo/a.c
printf '#!/bin/sh\necho "//tools/scenario:runner /bin/true"\n' > buck2
printf '#!/bin/sh\necho "relations: judged 0"\n' > tools/scenario/changed_variants.sh
cat > tools/scenario/run.sh <<'S'
#!/usr/bin/env bash
[ ! -e "$SAID/red" ] || printf 'FAIL scenarios/demo/one.jsonl (3 checks)\n  one: the golden differs\n'
[ ! -e "$SAID/long" ] || for number in {1..60}; do echo "  one: detail $number"; done
for number in {1..300}; do echo "ok   scenarios/demo/$number.jsonl (3 checks)"; done
[ ! -e "$SAID/red" ] || { echo "scenarios: 300 of 301 passed"; exit 1; }
echo "scenarios: 300 of 300 passed"
S
# the sweeps over all pages: each notes its words; red-NAME: what it says, and exit 1
whole="$(sed -nE 's/^whole=\(([a-z_ ]+)\).*/\1/p' .github/factory/check.sh)"
[ -n "$whole" ] || { echo "factory_check_test: check.sh has no list of the sweeps over all pages" >&2; exit 1; }
for name in $whole; do
  cat > "tools/scenario/explore/$name.mjs" <<'S'
import { appendFileSync, existsSync, readFileSync } from 'node:fs';
import { basename, join } from 'node:path';

const name = basename(process.argv[1], '.mjs');
const red = join(process.env.SAID, `red-${name}`);
appendFileSync(join(process.env.SAID, 'whole'), `${[name, ...process.argv.slice(2)].join(' ')}\n`);
if (existsSync(red)) process.stdout.write(readFileSync(red));
console.log(`${name}: judged 3 pages`);
process.exit(existsSync(red) ? 1 : 0);
S
done
chmod +x buck2 tools/scenario/*.sh
git init -q . && git add -A && git -c user.name=t -c user.email=t@t commit -qm base
echo after > demo/a.c
export BUCK2="$PWD/buck2" SAID="$work"
fail() { echo "factory_check_test: $1" >&2; cat "$work/said" >&2; exit 1; }
judge() { # judge CODE LAST: check.sh ends with CODE and the last line LAST
  local code=0
  .github/factory/check.sh > "$work/said" 2>&1 || code=$?
  [ "$code" = "$1" ] || fail "exit $code, not $1"
  [ "$(tail -n 1 "$work/said")" = "$2" ] || fail "the last line is not \"$2\""
}
judge 0 "CHECKS GREEN: 4"
[ "$(sort "$work/whole")" = "$(tr ' ' '\n' <<< "$whole" | sort)" ] || fail "the sweeps over all pages are not played once each, without a word: $(cat "$work/whole")"
for name in $whole; do
  grep -qx "$name.mjs: exit 0 | $name: judged 3 pages" "$work/said" || fail "$name.mjs is not told"
  { echo 'FAIL One: a rule: is wrong'; for number in {1..40}; do echo "detail $number"; done; } > "$work/red-$name"
  judge 1 "CHECKS RED: $name.mjs"
  grep -qx '    FAIL One: a rule: is wrong' "$work/said" || fail "the finding of $name.mjs is not told"
  rm "$work/red-$name"
done
for name in $whole; do : > "$work/red-$name"; done
judge 1 "CHECKS RED: $(sed -E 's/ |$/.mjs, /g; s/, $//' <<< "$whole")" # each of them is told
rm "$work"/red-*
for rule in nothing_lost advice_works refusal_says; do # limits.mjs writes its findings without FAIL, before what it judged
  { echo "$rule: a chat: 3 texts are lost"; for number in {1..40}; do echo "detail $number"; done; } > "$work/red-limits"
  judge 1 "CHECKS RED: limits.mjs"
  grep -qx "    FAIL $rule: a chat: 3 texts are lost" "$work/said" || fail "the finding of $rule is not told"
done
rm "$work/red-limits"
touch "$work/red"
judge 1 "CHECKS RED: all scenarios"
grep -q '^    FAIL scenarios/demo/one.jsonl' "$work/said" || fail "the failed scenario is not named"
grep -q '^      one: the golden differs' "$work/said" || fail "the reason is not said"
! grep -q '^    ok ' "$work/said" || fail "lines of green scenarios stand in the way"
touch "$work/long"
judge 1 "CHECKS RED: all scenarios"
grep -q '^    FAIL scenarios/demo/one.jsonl' "$work/said" || fail "with 60 lines of details the failed scenario is not named"
rm "$work/red" "$work/long"
# the same size and time as in the index, as after two writes in one second: only the content tells that the file differs
echo first > demo/a.c
touch -d '2026-01-01 00:00:00 UTC' demo/a.c
git config core.trustctime false
git add demo/a.c && git -c user.name=t -c user.email=t@t commit -qm first
echo other > demo/a.c
touch -d '2026-01-01 00:00:00 UTC' demo/a.c
[ -z "$(git diff --name-only)" ] || fail "git itself sees the change, so the case tries nothing"
judge 0 "CHECKS GREEN: 4"
git config core.ignoreStat true
judge 0 "CHECKS GREEN: 4"
git config --unset core.ignoreStat
git update-index --assume-unchanged demo/a.c
judge 0 "CHECKS GREEN: 4"
git update-index --no-assume-unchanged demo/a.c
rm demo/a.c && git checkout -q -- demo/a.c # git too would trust the time and leave it
nothing="CHECKS RED: no file differs from HEAD; give the commit your change began from"
judge 1 "$nothing"
# a file that the clone leaves out is no change; the same mark on a file that is there hides nothing
echo words > words.md
git add words.md && git -c user.name=t -c user.email=t@t commit -qm words
git update-index --skip-worktree words.md && rm words.md
judge 1 "$nothing"
git update-index --skip-worktree demo/a.c && echo hidden > demo/a.c
judge 0 "CHECKS GREEN: 4"
git update-index --no-skip-worktree demo/a.c && rm demo/a.c && git checkout -q -- demo/a.c
# a new file alone, which nobody added, also with a name that git writes in quotes
for name in demo/b.c $'demo/one\ntwo"\t.c'; do
  echo new > "$name"
  before="$(git ls-files --stage)"
  judge 0 "CHECKS GREEN: 4"
  [ "$(git ls-files --stage)" = "$before" ] || fail "the caller's index is another one afterwards"
  rm "$name"
done
# the sweeps, with stand-ins that take the names they are called with
sweeps="$(sed -nE 's/^sweeps=\((.*)\)$/\1/p' .github/factory/check.sh)"
[ -n "$sweeps" ] || fail "check.sh has no list of sweeps"
# each sweep of ci.yml that takes scenario files is in the list; one that check.sh has and ci.yml has not would be red by itself
left_out="$(sed -nE 's/^# +so far\. Not here, for they are longer: ([a-z_, ]+);.*/\1/p' .github/factory/check.sh)"
for name in $(grep -oE 'node tools/scenario/explore/[a-z_]+\.mjs' "$root/.github/workflows/ci.yml" | sed -E 's#.*/(.*)\.mjs#\1#' | sort -u); do
  [[ " $sweeps" == *" $name:"* || " $whole " == *" $name "* ]] || grep -qw "$name" <<< "$left_out" || fail "check.sh neither plays $name.mjs of ci.yml nor says that it is left out"
  ! grep -qE '^//.*\[SCENARIO\.jsonl' "$root/tools/scenario/explore/$name.mjs" || [[ " $sweeps" == *" $name:"* ]] || fail "$name.mjs of ci.yml takes scenario files and is not in sweeps of check.sh"
done
# a sweep over all pages gets the words of the hosted job: none
for name in $whole; do
  grep -qF "node tools/scenario/explore/$name.mjs 2>&1" "$root/.github/workflows/ci.yml" || fail "ci.yml calls $name.mjs with other words, or not at all"
done
# and each looks at the scenarios that its own list function gives it when none is named
for each in $sweeps; do
  case "$each" in
    *:every) list=everyOpening ;;
    *:default) list=defaultScenarios ;;
    *) continue ;;
  esac
  grep -q "$list(root" "$root/tools/scenario/explore/${each%:*}.mjs" || fail "${each%:*}.mjs does not look at $list"
done
mkdir -p tools/scenario/explore .github/workflows scenarios/packages scenarios/demo
cp "$root/.github/workflows/ci.yml" .github/workflows/
cat > tools/scenario/explore/sweep.mjs <<'S'
import { appendFileSync, existsSync, readFileSync, readdirSync } from 'node:fs';
import { basename, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const said = process.env.SAID;
export const everyOpening = (root) => ['demo', 'packages'].flatMap((folder) => readdirSync(join(root, 'scenarios', folder)).filter((name) => name !== 'same.jsonl').map((name) => join(root, 'scenarios', folder, name)));
export const defaultScenarios = (root) => everyOpening(root).filter((file) => file.includes('/packages/'));
if (process.argv[1] && fileURLToPath(import.meta.url).endsWith('/' + basename(process.argv[1]))) {
  const name = basename(process.argv[1], '.mjs');
  appendFileSync(join(said, 'calls'), `${[name, ...process.argv.slice(2)].join(' ')}\n`);
  // hang-NAME: with a file named; hang-job-NAME: without one; says-NAME: these lines and exit 1
  if (existsSync(join(said, `hang-${process.argv.length === 2 ? 'job-' : ''}${name}`))) await new Promise((done) => { setTimeout(done, 30000); });
  if (existsSync(join(said, `says-${name}`))) {
    process.stdout.write(readFileSync(join(said, `says-${name}`)));
    process.exit(1);
  }
  const [bad, idle] = [`bad-${name}`, `idle-${name}`].map((word) => existsSync(join(said, word)));
  if (bad && existsSync(join(said, 'named')) && process.argv.length === 2) process.exit(0);
  if (bad) console.log('scenarios/packages/new.jsonl: a rule: first: is wrong');
  console.log(`a rule: 0 things in 1 openings; ${bad ? 1 : 0} fail, known none, 0.1 s`);
  process.exitCode = bad || idle ? 1 : 0;
}
S
for each in $sweeps; do [ "${each%:*}" = sweep ] || cp tools/scenario/explore/sweep.mjs "tools/scenario/explore/${each%:*}.mjs"; done
echo '{"type":"module"}' > package.json
mkdir -p platform/web/tests/live # the real one: factory_early_test.sh
cat > platform/web/tests/live/early.mjs <<'S'
import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';

const red = join(process.env.SAID, 'red-early');
if (existsSync(red)) process.stdout.write(readFileSync(red));
console.log(`early_live: ${process.argv.slice(2).join(' ')}`);
process.exit(existsSync(red) ? 1 : 0);
S
cat > .github/factory/live.sh <<'S' # the real one: factory_live_test.sh
#!/usr/bin/env bash
[ -z "${GIT_INDEX_FILE:-}" ] || exit 9
printf '%s\n' "$@" >> "$SAID/browser"
[ ! -e "$SAID/live" ] || . "$SAID/live"
echo "live: all played"
S
chmod +x .github/factory/live.sh
echo '{}' > scenarios/packages/old.jsonl
cat > tools/scenario/self.sh <<'S'
#!/usr/bin/env bash
[ ! -e "$SAID/steps" ] || { cat "$SAID/steps"; exit 1; }
[ -e "$SAID/broken" ] || { echo "self_test: ok"; exit 0; }
echo 'AssertionError [ERR_ASSERTION]: two is not three'
for number in {1..60}; do echo "    at line $number"; done
printf 'self_test: x_test.mjs failed\nself_test: ran 1 tests\n'
exit 1
S
mkdir -p tools/scenario/tests && cp tools/scenario/self.sh tools/scenario/tests/self_test.sh && chmod +x tools/scenario/tests/self_test.sh
git add -A && git -c user.name=t -c user.email=t@t commit -qm sweeps
calls() { [ "$(sort "$work/calls" 2> /dev/null)" = "$1" ] || fail "the sweeps were called otherwise: $(cat "$work/calls" 2>&1)"; }
echo after > demo/a.c
judge 0 "CHECKS GREEN: 4"
calls ""
[ ! -e "$work/browser" ] || fail "a browser plays, and no scenario changed"
rm demo/a.c && git checkout -q -- demo/a.c
echo '{}' > scenarios/packages/new.jsonl
judge 0 "CHECKS GREEN: 8"
[ "$(cat "$work/browser")" = scenarios/packages/new.jsonl ] || fail "not the new scenario alone is played in Chrome"
grep -qx 'changed scenarios in Chrome: exit 0 | live: all played' "$work/said" || fail "the browser is not told"
new=scenarios/packages/new.jsonl
calls "$(for each in $sweeps; do [ "$each" = reach:default ] && echo "reach --densities touch,compact --scales 100 $new" || echo "${each%:*} $new"; done | sort)"
grep -qx 'steps in a browser: exit 0 | early_live: . HEAD' "$work/said" || fail "the steps of a new scenario are not looked at"
echo "FAIL $new:3: a step: a cure" > "$work/red-early"
judge 1 "CHECKS RED: steps in a browser"
grep -qxF "    FAIL $new:3: a step: a cure" "$work/said" || fail "the step that no browser can play is not told"
rm "$work/red-early" "$work/calls"
# what the browser saw otherwise is red, and what it did not play is never green without saying so
printf 'echo "FAIL %s:22: by mouse: three actions"\necho "live: 1 red"\nexit 1\n' "$new" > "$work/live"
judge 1 "CHECKS RED: changed scenarios in Chrome"
grep -qxF "    FAIL $new:22: by mouse: three actions" "$work/said" || fail "the finding of the browser is not told"
grep -qxF "    again: .github/factory/live.sh $new" "$work/said" || fail "the command for the browser is not told"
printf 'echo "NOT PLAYED, no Chrome: %s"\necho "live: 0 red"\nexit 3\n' "$new" > "$work/live"
judge 0 "CHECKS GREEN: 8, but NOT ALL PLAYED: 1 scenarios not all played in Chrome"
grep -qxF "    NOT PLAYED, no Chrome: $new" "$work/said" || fail "what no browser played is not named"
grep -qx 'changed scenarios in Chrome: exit 0 | live: 0 red, NOT ALL PLAYED' "$work/said" || fail "a browser that did not play counts as played"
SWEEPS_WITHIN=0 judge 0 "CHECKS GREEN: 8, but NOT ALL PLAYED: 1 scenarios missed a sweep, 1 scenarios not all played in Chrome"
for code in 1 3 127; do # nor does an end that says nothing count as green
  echo "exit $code" > "$work/live"
  judge 1 "CHECKS RED: changed scenarios in Chrome"
done
rm -f "$work/live" "$work/calls"
touch "$work/idle-cut"
judge 0 "CHECKS GREEN: 8"
grep -q '^    nothing to judge there for cut$' "$work/said" || fail "a sweep without anything to judge is not told"
touch "$work/bad-smooth" "$work/bad-both"
judge 1 "CHECKS RED: smooth.mjs, both.mjs"
grep -qxF "    again: node tools/scenario/explore/both.mjs $new" "$work/said" || fail "the command of the red sweep is not told"
grep -qxF "    FAIL $new: a rule: first: is wrong" "$work/said" || fail "the finding of the red sweep is not told"
rm "$work"/bad-*
# rows.mjs is harder on a page that is named: only its run as the job does it makes red
touch "$work/bad-rows" "$work/named" && rm "$work/calls"
judge 0 "CHECKS GREEN: 8"
[ "$(grep '^rows' "$work/calls")" = "rows $new"$'\nrows' ] || fail "rows is not judged again over the pages of the job"
rm "$work/named"
judge 1 "CHECKS RED: rows.mjs"
grep -qx '    again: node tools/scenario/explore/rows.mjs' "$work/said" || fail "the command of the red rows is not told"
rm "$work"/bad-* "$work"/idle-* "$work/calls"
# the page of a demo is no page of reach, twins and rows; one that opens like an earlier page is none of most sweeps
mv "$new" scenarios/demo/same.jsonl
judge 0 "CHECKS GREEN: 8"
calls "$(printf '%s scenarios/demo/same.jsonl\n' both many)"
grep -q 'opens like an earlier page.*: scenarios/demo/same.jsonl$' "$work/said" || fail "a page that most sweeps leave out is not told"
mv scenarios/demo/same.jsonl "$new"
# only the closing line of a sweep says that nothing was there to judge, and no finding stands beside it
idle() { # idle NAME LINE...: the sweep NAME says these lines and ends with 1, which is told as nothing to judge
  printf '%s\n' "${@:2}" > "$work/says-$1"
  judge 0 "CHECKS GREEN: 8"
  grep -qx "    nothing to judge there for $1" "$work/said" || fail "$1.mjs without anything to judge is not told"
  rm "$work/says-$1"
}
hidden() { # hidden LINE...: the same of cut.mjs, which is red, with the first line as its finding
  printf '%s\n' "$@" > "$work/says-cut"
  judge 1 "CHECKS RED: cut.mjs"
  grep -qxF "    FAIL ${1#FAIL }" "$work/said" || fail "the finding is not told"
  rm "$work/says-cut"
}
none='cut_reads: 0 cut texts tried in 1 openings, 0 stay cut; 0 fail, known none, 0.1 s'
hidden "$new: cut_reads: t (Text): \"1 done; 0 fail, all\" stays cut at 9 px" "${none/; 0 fail/; 1 fail}"
hidden "scenarios/packages/new; 0 fail,.jsonl: cut_reads: it broke off" "${none/; 0 fail/; 1 fail}"
hidden "FAIL $new: it broke off" "$none"
idle cut "$none"
idle turn 'turned_back: 0 taps in 1 openings, 0 fail, known none, 0.1 s'
idle finger 'finger_reaches: 0 places that a wheel moves, in 1 openings; 0 fail, known 0 (none), 0.1 s' 'finger_reaches: not judged: small 0'
# a red rows whose run over the pages of the job does not end was not cleared
touch "$work/bad-rows" "$work/hang-job-rows"
SWEEPS_WITHIN=10 FILE_WITHIN=5 judge 1 "CHECKS RED: rows.mjs, and NOT ALL PLAYED: 1 scenarios missed a sweep"
grep -qxF "    FAIL $new: a rule: first: is wrong" "$work/said" || fail "the finding of the undecided rows is not told"
grep -qxF "    again: node tools/scenario/explore/rows.mjs $new" "$work/said" || fail "the file of the undecided rows is not named"
rm "$work"/bad-* "$work"/hang-*
# a file that does not end is red, and the last line says what had no time left because of it
unplayed() { sed -E 's/:[a-z]+//g; s/^/ /' <<< "$1"; }
touch "$work/hang-smooth"
SWEEPS_WITHIN=5 FILE_WITHIN=5 judge 1 "CHECKS RED: smooth.mjs, and NOT ALL PLAYED: 1 scenarios missed a sweep"
grep -qxF "    FAIL $new: does not end within 5 s" "$work/said" || fail "the file that does not end is not named"
grep -qxF "    NOT PLAYED, no time left: $new:$(unplayed "${sweeps#* }")" "$work/said" || fail "what had no time left is not named"
rm "$work/hang-smooth"
SWEEPS_WITHIN=0 judge 0 "CHECKS GREEN: 8, but NOT ALL PLAYED: 1 scenarios missed a sweep"
grep -q '^sweeps of changed scenarios: exit 0 .*NOT ALL PLAYED$' "$work/said" || fail "a sweep without time counts as played"
grep -qxF "    NOT PLAYED, no time left: $new:$(unplayed "$sweeps")" "$work/said" || fail "what was not played is not named"
# whatever a file is called, it goes through every sweep, is told as it is, and its name is only a name
rm "$new"
names=('a b' 'größe' 'new; 0 fail,' "it's \$(touch ran)\`touch ran\`]" $'one\ntwo"\t*')
for name in "${names[@]}"; do echo '{}' > "scenarios/packages/$name.jsonl"; done
rm "$work/calls"
judge 0 "CHECKS GREEN: 8"
calls "$(for name in "${names[@]}"; do
  for each in $sweeps; do [ "$each" = reach:default ] && echo "reach --densities touch,compact --scales 100 scenarios/packages/$name.jsonl" || echo "${each%:*} scenarios/packages/$name.jsonl"; done
done | sort)"
! grep -q 'opens like an earlier page' "$work/said" || fail "a name is taken for a page that opens like an earlier one"
SWEEPS_WITHIN=0 judge 0 "CHECKS GREEN: 8, but NOT ALL PLAYED: ${#names[@]} scenarios missed a sweep"
for name in "${names[@]}"; do
  grep -qxF "    NOT PLAYED, no time left: scenarios/packages/${name//[$'\n\t']/?}.jsonl:$(unplayed "$sweeps")" "$work/said" || fail "\"$name\" is not told as it is"
done
touch "$work/bad-both"
judge 1 "CHECKS RED: both.mjs"
grep -qxF "    again: node tools/scenario/explore/both.mjs scenarios/packages/a\\ b.jsonl" "$work/said" || fail "the command does not quote the name"
rm "$work/bad-both"
[ -z "$(find . -name ran)" ] || fail "a name was run"
for name in "${names[@]}"; do rm "scenarios/packages/$name.jsonl"; done
echo '{}' > "$new"
touch "$work/broken"
judge 1 "CHECKS RED: self test of the scenario tools"
for each in 'AssertionError [ERR_ASSERTION]: two is not three' 'self_test: x_test.mjs failed'; do
  grep -qxF "    FAIL $each" "$work/said" || fail "of a red self test the line \"$each\" is not kept"
done
rm "$work/broken"
# its own words about what is red come first, not the failures that a red step expects and tells with all the rest
{
  echo '---- wrong_scenario: exit 1 after 3 s; all that it said:'
  for number in {1..12}; do echo "FAIL case/wrong.jsonl: expected $number"; done
  printf 'self_test: %s\n' 'the report shows no action' 'ran 61 of 61 steps, 6 side by side, in 60 s; the longest: both 40 s' \
    'wrong_scenario: exit 1 after 3 s: the report shows no action; alone: self_test.sh --step wrong_scenario' 'hover: ended by signal 9' 'RED: wrong_scenario, hover'
} > "$work/steps"
judge 1 "CHECKS RED: self test of the scenario tools"
[ "$(grep '^    FAIL ' "$work/said" | head -n 4)" = "    FAIL self_test: RED: wrong_scenario, hover
    FAIL self_test: wrong_scenario: exit 1 after 3 s: the report shows no action; alone: self_test.sh --step wrong_scenario
    FAIL self_test: hover: ended by signal 9
    FAIL case/wrong.jsonl: expected 1" ] || fail "the reasons of a red self test do not stand first"
rm "$work/steps"
git rm -q --cached tools/scenario/explore/swipe.mjs && rm tools/scenario/explore/swipe.mjs
judge 1 "CHECKS RED: sweeps of changed scenarios"
"$root/tools/ci/tests/factory_closing_test.sh"
"$root/tools/ci/tests/factory_early_test.sh"
"$root/tools/ci/tests/factory_warm_test.sh"
"$root/tools/ci/tests/factory_counts_test.sh"
"$root/tools/ci/tests/factory_live_test.sh"
echo "factory_check_test: ok"
