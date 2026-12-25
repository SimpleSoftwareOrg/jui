#!/usr/bin/env bash
# platform/web/tests/flaky.sh LIST: every scenario the live pass named as failing only sometimes, played 20 times (FLAKY_TIMES) in the
# pass it failed in, without the retry. LIST has a line per failure: path below scenarios/ without .jsonl, chrome|webgl|webkit, 1 for touch else 0, and
# the wrong digest or -. The same wrong digest twice is a second state of the program and no chance: red whatever the 20 runs say.
# It comes from artifacts of pull request runs, so a line that is anything else is refused. Exit 0: the list is empty, or every run holds
# and no digest is named twice.
# JUI_WEB_CACHE and BUCK2 as in run.sh. WebKit lines are only printed: that pass has its own nightly job.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_WEB_CACHE:-$root/buck-out/jui-web}"
times="${FLAKY_TIMES:-20}"
[[ "$times" =~ ^([1-9][0-9]?|100)$ ]] || { echo "flaky: FLAKY_TIMES=$times is not 1 to 100" >&2; exit 2; }
all="$(sort "$1")"
list="$(cut -f1-3 <<< "$all" | sort -u)"
[ -n "$list" ] || { echo "flaky: no scenario to repeat"; exit 0; }
while IFS=$'\t' read -r scenario browser touch wrong more; do
  [[ "$scenario" =~ ^[a-z0-9_]+(/[a-z0-9_]+)+$ && "$browser" =~ ^(chrome|webgl|webkit)$ && "$touch" =~ ^[01]$ && "$wrong" =~ ^([0-9a-f]{16}|-)$ && -z "$more" ]] \
    || { echo "flaky: not a line of the list" >&2; exit 2; }
done <<< "$all"
code=0
while IFS= read -r again; do
  [ -z "$again" ] || { echo "FAIL flaky: the same wrong digest in two runs, a second state: ${again//$'\t'/ }"; code=1; }
done <<< "$(uniq -d <<< "$all" | grep -v -e $'\t-$' || true)"
JUI_WEB_STAGE_ONLY="$cache/stage.paths" env -u LIVE_SHARD "$here/run.sh"
mapfile -t built < "$cache/stage.paths"
icd="${LVP_ICD:-/usr/share/vulkan/icd.d/lvp_icd.json}"
[ -f "$icd" ] || icd=""
node "$here/watch_1976_stage.mjs" "$root/platform/web/js" "$cache/stage/js"
google-chrome --version || true
curl -fsSL --retry 3 -o "$cache/chrome159.zip" https://storage.googleapis.com/chrome-for-testing-public/159.0.8154.112/linux64/chrome-linux64.zip
rm -rf "$cache/chrome159" && mkdir "$cache/chrome159" && unzip -q "$cache/chrome159.zip" -d "$cache/chrome159"
export CHROME="$cache/chrome159/chrome-linux64/chrome" CHROME_DEVEL_SANDBOX=/opt/google/chrome/chrome-sandbox
echo "watch: plays with $("$CHROME" --version)"
red=0
for play in $(seq "$times"); do
  node --experimental-websocket "$here/watch_1976.mjs" "$root" "$cache/stage" "$cache/chrome-profile-watch" "$icd" > "$cache/watch.log" 2>&1 && by=ok || by=red
  echo "play $play: $by"
  [ "$by" = ok ] && [ "$play" != 1 ] || { cat "$cache/watch.log"; }
  [ "$by" = ok ] || red=$((red + 1))
done
echo "watch: $red red"
exit 0
for pass in "chrome 0" "chrome 1" "webgl 0" "webgl 1"; do
  read -r browser touch <<< "$pass"
  runs=()
  while IFS=$'\t' read -r scenario in by; do
    [ "$in $by" = "$pass" ] && [ -f "$root/scenarios/$scenario.jsonl" ] || continue
    for _ in $(seq "$times"); do runs+=("$root/scenarios/$scenario.jsonl"); done
  done <<< "$list"
  [ "${#runs[@]}" -gt 0 ] || continue
  settings=(LIVE_RETRY=0)
  [ "$touch" = 0 ] || settings+=(LIVE_TOUCH=1)
  # the core each of these passes had (run.sh)
  if [ "$browser" = chrome ]; then settings+=(LIVE_CORE=recording); else settings+=(JUI_WEBGL=1 LIVE_CORE=plain); fi
  env "${settings[@]}" RING_CHECK="${built[0]}" node --experimental-websocket "$here/scenario_live.mjs" "$root" "$cache/stage" \
    "$cache/chrome-profile-flaky-$browser-$touch" "$icd" "${built[1]}" "${runs[@]}" || code=1
done
grep -P '\twebkit\t' <<< "$list" | sed 's/^/flaky: not repeated, WebKit: /' || true
exit "$code"
