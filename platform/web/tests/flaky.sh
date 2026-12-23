#!/usr/bin/env bash
# platform/web/tests/flaky.sh LIST: every scenario the live pass named as failing only sometimes, played 20 times in the pass it failed
# in, without the retry. LIST has a line per scenario: path below scenarios/ without .jsonl, chrome|webgl|webkit, 1 for touch else 0.
# It comes from artifacts of pull request runs, so a line that is anything else is refused. Exit 0: the list is empty or every run holds.
# JUI_WEB_CACHE and BUCK2 as in run.sh. WebKit lines are only printed: that pass has its own nightly job.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_WEB_CACHE:-$root/buck-out/jui-web}"
times=20
list="$(sort -u "$1")"
[ -n "$list" ] || { echo "flaky: no scenario to repeat"; exit 0; }
while IFS=$'\t' read -r scenario browser touch more; do
  [[ "$scenario" =~ ^[a-z0-9_]+(/[a-z0-9_]+)+$ && "$browser" =~ ^(chrome|webgl|webkit)$ && "$touch" =~ ^[01]$ && -z "$more" ]] \
    || { echo "flaky: not a line of the list" >&2; exit 2; }
done <<< "$list"
JUI_WEB_STAGE_ONLY="$cache/stage.paths" env -u LIVE_SHARD "$here/run.sh"
mapfile -t built < "$cache/stage.paths"
icd="${LVP_ICD:-/usr/share/vulkan/icd.d/lvp_icd.json}"
[ -f "$icd" ] || icd=""
code=0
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
  [ "$browser" = chrome ] || settings+=(JUI_WEBGL=1)
  env "${settings[@]}" RING_CHECK="${built[0]}" node --experimental-websocket "$here/scenario_live.mjs" "$root" "$cache/stage" \
    "$cache/chrome-profile-flaky-$browser-$touch" "$icd" "${built[1]}" "${runs[@]}" || code=1
done
grep -P '\twebkit\t' <<< "$list" | sed 's/^/flaky: not repeated, WebKit: /' || true
exit "$code"
