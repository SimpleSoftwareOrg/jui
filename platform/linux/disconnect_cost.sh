#!/usr/bin/env bash
# platform/linux/disconnect_cost.sh [SECONDS]: what the window costs while its agent is away: the instructions that jui-linux takes in SECONDS (default 60)
# after the connection ended, on a headless Weston of its own. Prints one line of JSON. Run by hand. Needs jui-linux (build.sh), weston (WESTON
# overrides), node and perf; JUI_RASTER picks the renderer (default cpu).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
app_bin="$cache/linux/jui-linux"
[ -x "$app_bin" ] || { echo "disconnect_cost: missing $app_bin" >&2; exit 1; }
seconds="${1:-60}"
[[ $seconds =~ ^[1-9][0-9]*$ ]] || { echo "usage: platform/linux/disconnect_cost.sh [SECONDS]" >&2; exit 2; }
work="$(mktemp -d /tmp/jui-dc.XXXXXX)"
started=()
trap 'kill "${started[@]}" 2> /dev/null || true; wait; rm -r "$work"' EXIT
mkdir -m 700 "$work/runtime"
export XDG_RUNTIME_DIR="$work/runtime" NO_AT_BRIDGE=1 JUI_RASTER="${JUI_RASTER:-cpu}"
there() { # there FILE: waits until it is there, up to 20 s
  local _
  for _ in {1..200}; do [ ! -e "$1" ] || return 0; sleep 0.1; done
  echo "disconnect_cost: ${1##*/} did not come" >&2
  return 1
}
"${WESTON:-weston}" --backend=headless --width=1024 --height=720 --socket=cost --idle-time=0 > "$work/weston.log" 2>&1 &
started+=("$!")
there "$XDG_RUNTIME_DIR/cost" || { cat "$work/weston.log" >&2; exit 1; }
node "$here/agent_stub.mjs" socket "$work/agent.sock" close "$work/ready" "$work/sent" Ready > /dev/null &
agent=$!
started+=("$agent")
there "$work/ready"
WAYLAND_DISPLAY=cost "$app_bin" --connect "unix:$work/agent.sock" > /dev/null 2> "$work/app.log" &
app=$!
started+=("$app")
there "$work/sent"
wait "$agent"
perf stat -x, -o "$work/count" -e instructions:u -p "$app" -- sleep "$seconds" || { echo "disconnect_cost: perf could not count, or the window ended before" >&2; cat "$work/app.log" >&2; exit 1; }
code=0
kill -TERM "$app"
wait "$app" || code=$?
awk -F, -v raster="$JUI_RASTER" -v seconds="$seconds" -v code="$code" '$3 ~ /^instructions/ && $1 ~ /^[0-9]+$/ {
  printf "{\"raster\":\"%s\",\"seconds\":%d,\"instructions\":%s,\"exit_code\":%d}\n", raster, seconds, $1, code; found = 1 } END { exit !found }' "$work/count" ||
  { echo "disconnect_cost: perf gave no number" >&2; cat "$work/count" >&2; exit 1; }
[ "$code" = 0 ] || { cat "$work/app.log" >&2; exit 1; }
