#!/usr/bin/env bash
# tools/ci/tests/factory_live_test.sh: .github/factory/live.sh tells what a browser saw in a few short lines, each with the file and the line, and is
# never green when a scenario was not played, for want of time or of a Chrome. A small repository with stand-ins for platform/web/tests/run.sh
# and the player, which says what the real one said of jui#2263; nothing is built. The seconds of live.sh are those of this test. What is waited for
# writes into a FIFO. factory_check_test.sh calls it.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/repo/.github/factory" "$work/repo/platform/web/tests" "$work/repo/scenarios/packages"
cd "$work/repo"
cp "$root/.github/factory/live.sh" .github/factory/
echo '{"type":"module"}' > package.json
export SAID="$work" CHROME=/bin/true
unset LIVE_WITHIN
# Every bash started here reads this first. A pause lasts until the players have ended; but where $SAID/slow-one names a second, a pause is one
# second, and the scenario "one" goes on when that second has come.
cat > "$work/clock" <<'S'
now=0
unset SECONDS
printf -v SECONDS '%d' "$now"
sleep() {
  local second=never
  [ ! -e "$SAID/slow-one" ] || second="$(< "$SAID/slow-one")"
  if [ "$second" != never ]; then
    [ "$now" != 0 ] || timeout 60 head -n 2 <> "$SAID/begun" > "$SAID/came" || echo "the players do not begin" >&2
    now=$((now + $1))
    printf -v SECONDS '%d' "$now"
    [ "$now" -ge "$second" ] || return 0
    timeout 60 tee "$SAID/go-mouse" "$SAID/go-touch" <<< go > "$SAID/came" || echo "the players are gone" >&2
  fi
  builtin wait
}
wait() { # live.sh waits for a player when it has written its number into a file
  [ "$#" = 0 ] || [ ! -p "$SAID/players" ] || echo "$1" > "$SAID/players"
  builtin wait "$@"
}
S
export BASH_ENV="$work/clock"
mkfifo "$work/begun" "$work/go-mouse" "$work/go-touch"
cat > platform/web/tests/run.sh <<'S'
#!/usr/bin/env bash
cd "$(dirname "$0")/../../.."
if [ -n "${JUI_WEB_LIST:-}" ]; then
  [ "$LIVE_PART" = live ] || exit 2
  [ ! -e "$SAID/half" ] || { echo "node LIVE_TOUCH= platform/web/tests/scenario_live.mjs $PWD $PWD/scenarios/packages/one.jsonl"; echo "no list" >&2; exit 7; }
  echo "node LIVE_TOUCH= JUI_WEBGL= platform/web/tests/scenario_live.mjs $PWD$(printf ' %s' "$PWD"/scenarios/packages/[!f]*.jsonl)"
  echo "node LIVE_TOUCH=1 JUI_WEBGL= platform/web/tests/scenario_live.mjs $PWD$(printf ' %s' "$PWD"/scenarios/packages/[!m]*.jsonl)"
  echo "node LIVE_TOUCH=1 JUI_WEBGL= platform/web/tests/trouble_test.mjs $PWD/scenarios/other/one.jsonl"
  exit
fi
echo "built" >> "$SAID/builds"
[ ! -e "$SAID/broken" ] || { echo "Action failed: jui//core:core"; exit 3; }
mkdir -p "$JUI_WEB_CACHE/stage"
printf '/bin/true\n/bin/true\n' > "$JUI_WEB_STAGE_ONLY"
S
cat > platform/web/tests/scenario_live.mjs <<'S'
import { appendFileSync, existsSync, mkdirSync, readFileSync } from 'node:fs';
import { basename, join } from 'node:path';

const said = process.env.SAID;
const [root, stage, , , runner, ...paths] = process.argv.slice(2);
const pass = process.env.LIVE_TOUCH ? 'touch' : 'mouse';
if (!existsSync(stage) || !existsSync(runner) || !process.env.RING_CHECK || process.env.LIVE_CORE !== 'recording' || process.env.JUI_WEBGL) throw new Error('called otherwise');
if (existsSync(join(said, 'no-chrome'))) throw new Error('chrome did not start (twice): no sandbox');
let failed = 0;
for (const [index, path] of paths.entries()) {
  try { mkdirSync(join(process.env.LIVE_QUEUE, String(index))); } catch { continue; }
  const name = basename(path, '.jsonl');
  if (existsSync(join(said, `breaks-${name}`))) throw new Error('the page is gone');
  if (existsSync(join(said, `slow-${name}`))) {
    appendFileSync(join(said, 'begun'), `${pass}\n`);
    readFileSync(join(said, `go-${pass}`));
  }
  const red = join(said, `red-${name}`);
  const bad = existsSync(red);
  console.log(`time: ${path.slice(`${root}/scenarios/`.length).replace(/\.jsonl$/, '')} 1.0 s`);
  console.log(`${bad ? 'FAIL' : 'ok  '} live scenario ${name} in Chrome (3 checks, 0 with the textarea focused)`);
  if (bad) process.stdout.write(readFileSync(red, 'utf8').replaceAll('MODE', pass));
  failed += bad ? 1 : 0;
}
console.log('live scenarios: that was all');
process.exit(failed ? 1 : 0);
S
chmod +x platform/web/tests/run.sh
fail() { echo "factory_live_test: $1" >&2; cat "$work/said" >&2; exit 1; }
judge() { # judge CODE LINES FILE...: live.sh on the files ends with CODE and says LINES
  local code=0 want="$1" lines="$2"
  shift 2
  .github/factory/live.sh "$@" > "$work/said" 2>&1 || code=$?
  [ "$code" = "$want" ] || fail "exit $code, not $want"
  [ "$(cat "$work/said")" = "$lines" ] || fail "it does not say: $lines"
}
last() { echo "live: $1 scenarios in Chrome by mouse and touch, $2 red, $3 not played in every pass"; }
at=scenarios/packages
for name in one two mouse_only finger_only 'a b'; do echo '{}' > "$at/$name.jsonl"; done
JUI_WEBGL=1 LIVE_TOUCH=1 judge 0 "$(last 5 0 0)" "$at/one.jsonl" "$PWD/$at/two.jsonl" "$at/mouse_only.jsonl" "$at/finger_only.jsonl" "$at/a b.jsonl"
! grep -q mouse_only buck-out/factory-live/touch/log || fail "a page of the mouse is played by touch"
! grep -q finger_only buck-out/factory-live/mouse/log || fail "a page of the finger is played by mouse"

# jui#2263: the browser sends each letter of a `type`, and a Space as key and as letter
action() { printf '{"name":"suggest","surfaceId":"main","timestamp":"2026-12-28T23:30:49.212Z","context":{"v":"%s"},"metadata":{"extensions":{"digest":"548cc624f2180051"}}}' "$1"; }
{
  echo "  scenario two, mode MODE, check 8: line 22: actions [$(action a),$(action 'a], expected [b')], expected [{\"name\":\"suggest\",\"context\":{\"v\":\"b\"}}]"
  echo '  scenario two, mode MODE, check 31, first failing check 8: line 73: digest 14774c8c1bb29406, native 431a06fb771254ee'
  echo "  scenario two, mode MODE, check 31, first failing check 8: line 73: actions [$(action c)], expected []"
  echo '  scenario two, mode MODE, check 32, first failing check 8: replay ring: a checked frame is not in the ring'
} > "$work/red-two"
judge 1 "FAIL $at/two.jsonl:22: by mouse and touch: the browser sent 2 actions suggest {\"v\":\"a\"}, suggest {\"v\":\"a], expected [b\"}; expected suggest {\"v\":\"b\"}
FAIL $at/two.jsonl:73: by mouse and touch: another picture than the native one; the browser sent the action suggest {\"v\":\"c\"}; expected none
FAIL $at/two.jsonl: by mouse and touch: replay ring: a checked frame is not in the ring
$(last 2 1 0)" "$at/one.jsonl" "$at/two.jsonl"
# a red one that says nothing more is told by its own line; many findings and long ones are cut, and every red file is named
: > "$work/red-two"
judge 1 "FAIL $at/two.jsonl: by mouse and touch: live scenario two in Chrome (3 checks, 0 with the textarea focused)
$(last 1 1 0)" "$at/two.jsonl"
for number in {1..30}; do echo "  scenario two, mode MODE, check $number: line $number: $(printf 'x%.0s' {1..900})"; done > "$work/red-two"
echo '  scenario finger_only, mode MODE, check 1: line 4: wrong' > "$work/red-finger_only"
! .github/factory/live.sh "$at/two.jsonl" "$at/finger_only.jsonl" > "$work/said" 2>&1 || fail "long findings are green"
[ "$(wc -l < "$work/said")" -le 10 ] && [ "$(wc -c < "$work/said")" -lt 3000 ] || fail "it says too much"
grep -qx "FAIL $at/finger_only.jsonl:4: by touch: wrong" "$work/said" || fail "the first finding of the second file is not told"
grep -qx 'FAIL and 23 more places' "$work/said" || fail "it does not say that it left some out"
rm "$work/red-two" "$work/red-finger_only"

# what had no time is named, and nothing of it is green; what begins in the last second has its time
echo 2 > "$work/slow-one"
LIVE_WITHIN=2 judge 0 "$(last 3 0 0)" "$at/one.jsonl" "$at/two.jsonl" "$at/a b.jsonl"
echo 3 > "$work/slow-one"
LIVE_WITHIN=2 judge 3 "NOT PLAYED by mouse, no time left: $at/two.jsonl $at/a b.jsonl
NOT PLAYED by touch, no time left: $at/two.jsonl $at/a b.jsonl
$(last 3 0 2)" "$at/one.jsonl" "$at/two.jsonl" "$at/a b.jsonl"
echo '  scenario one, mode MODE, check 1: line 2: wrong' > "$work/red-one"
LIVE_WITHIN=2 judge 1 "FAIL $at/one.jsonl:2: by mouse and touch: wrong
NOT PLAYED by mouse, no time left: $at/two.jsonl
NOT PLAYED by touch, no time left: $at/two.jsonl
$(last 2 1 1)" "$at/one.jsonl" "$at/two.jsonl"
rm "$work/slow-one" "$work/red-one"
# a Chrome that is not there costs no build, one that does not start is said; a player that breaks off is red
touch "$work/no-chrome"
judge 3 "NOT PLAYED by mouse, Chrome did not start: Error: chrome did not start (twice): no sandbox: $at/one.jsonl
NOT PLAYED by touch, Chrome did not start: Error: chrome did not start (twice): no sandbox: $at/one.jsonl
$(last 1 0 1)" "$at/one.jsonl"
rm "$work/no-chrome" "$work/builds"
CHROME=no-such-chrome judge 3 "NOT PLAYED, there is no Chrome here (CHROME): $at/one.jsonl" "$at/one.jsonl"
[ ! -e "$work/builds" ] || fail "it builds without a Chrome"
touch "$work/breaks-two"
judge 1 "FAIL the player: by mouse and touch: broke off with exit 1: Error: the page is gone
NOT PLAYED by mouse, the player broke off: $at/two.jsonl
NOT PLAYED by touch, the player broke off: $at/two.jsonl
$(last 2 1 1)" "$at/one.jsonl" "$at/two.jsonl"
rm "$work/breaks-two"
touch "$work/broken"
judge 1 "FAIL the page for the browser does not build, see buck-out/factory-live/build.log
Action failed: jui//core:core" "$at/one.jsonl"
rm "$work/broken"
# a list that broke off, and a second run beside the first
touch "$work/half"
judge 1 "FAIL platform/web/tests/run.sh does not say which scenarios it plays: no list" "$at/one.jsonl"
rm "$work/half"
exec 7> buck-out/factory-live.lock && flock 7
judge 1 "FAIL another live.sh runs in this tree, or buck-out/ cannot be written" "$at/one.jsonl"
exec 7>&-
# a signal to live.sh ends the players too, which are in groups of their own
echo never > "$work/slow-one"
mkfifo "$work/players" "$work/alive"
exec {told}<> "$work/players" {writes}<> "$work/alive" {alive}< "$work/alive"
setsid .github/factory/live.sh "$at/one.jsonl" > "$work/said" 2>&1 &
script=$!
exec {writes}>&- # now only live.sh and what it started can write into "alive"
timeout 60 head -n 2 <> "$work/begun" > "$work/came" && players="$(timeout 60 head -n 2 <&"$told")" || fail "the players do not begin"
[ "$(sort <<< "$players")" = "$(sort buck-out/factory-live/{mouse,touch}/player)" ] || fail "the files name other players than live.sh waits for"
kill -TERM "$script"
if ! timeout 60 cat <&"$alive"; then
  left=""
  for each in $players; do [[ ! "$each" =~ ^[0-9]+$ || "$each" -le 1 ]] || ! kill -TERM "$each" 2> /dev/null || left="$left $each"; done
  for each in mouse touch; do echo go 1<> "$work/go-$each"; done # whoever ignores the signal goes on and ends
  fail "players still run after the script was ended:$left"
fi
! wait "$script" || fail "a run that was ended is green"
rm "$work/slow-one" "$work/players"
mkdir scenarios/other && echo '{}' > scenarios/other/one.jsonl
judge 3 "NOT PLAYED, run.sh gives them to no pass: scenarios/other/one.jsonl
$(last 1 0 1)" scenarios/other/one.jsonl
judge 1 "live.sh: $at/none.jsonl is no file scenarios/*.jsonl" "$at/none.jsonl"
echo "factory_live_test: ok"
