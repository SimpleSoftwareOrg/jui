#!/usr/bin/env bash
# platform/web/tests/webkit.sh: the live scenarios' touch pass in Playwright's WebKit (#282), the closest headless stand-in for iOS Safari
# on Linux: WebKit's focus rules, touch-to-mouse compatibility events and inputmode handling, on a mobile context with touch. It stages
# the web build as run.sh does, starts the official Playwright image (pinned by digest) as a WebKit server on the host network, and plays
# every scenario under scenarios/ through scenario_live.mjs (JUI_WEBKIT; webkit.mjs maps its DevTools calls to Playwright). WebKit has no WebGPU
# there, so the driver renders with WebGL2 on the main thread; digests must still equal native. A scenario with a step WebKit cannot take
# (a finger that moves or is cancelled, IME composition) is skipped with the reason; a wheel goes in as the driver's wheel record. the `notLive` headers name
# the scenarios that fail here (pass webkit), which must still fail. The first shard also plays touch_field_test.mjs, field_word_test.mjs (#290) and
# password_test.mjs (#1225). Needs docker without sudo and Node 20.10 or later.
# LIVE_SHARD=K/N as in run.sh (nightly.yml runs the shards side by side). LIVE_NAMES (paths below scenarios/ without .jsonl) plays only
# those, each LIVE_TIMES times (1), without the retry and without the other tests. JUI_WEB_CACHE and BUCK2 as in run.sh; WEBKIT_PORT (default 39334). Exit 0: every scenario played holds.
set -euo pipefail
image="mcr.microsoft.com/playwright:v1.66.1-noble@sha256:6e51ecafc37cbc4a35e851b5610767561f89e7f0de7d2e91032b74a24f854199"
version="1.66.1"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_WEB_CACHE:-$root/buck-out/jui-web}"
port="${WEBKIT_PORT:-39334}"
JUI_WEB_STAGE_ONLY="$cache/stage.paths" env -u LIVE_SHARD "$here/run.sh"
mapfile -t built < "$cache/stage.paths"
playwright="$cache/playwright"
mkdir -p "$playwright"
if [ ! -f "$playwright/node_modules/playwright-core/package.json" ]; then
  docker run --rm -v "$playwright:/pw" -w /pw -u "$(id -u):$(id -g)" -e HOME=/pw -e npm_config_cache=/pw/.npm "$image" \
    npm install --no-audit --no-fund --ignore-scripts "playwright-core@$version" > /dev/null
fi
server="jui-webkit-$$"
docker run -d --rm --init --network host --name "$server" --memory 6g -v "$playwright:/pw:ro" -u "$(id -u):$(id -g)" -e HOME=/tmp "$image" \
  node /pw/node_modules/playwright-core/cli.js run-server --port "$port" --host 127.0.0.1 > /dev/null
trap 'docker rm -f "$server" > /dev/null 2>&1 || true' EXIT
exec {words}< <(exec docker logs -f "$server" 2>&1)
follower=$!
said="$(timeout 60 sed -u '/Listening/q' <&"$words")" || true
kill "$follower" 2> /dev/null || true
exec {words}<&-
[[ "$said" == *Listening* ]] || { echo "$said"; echo "FAIL webkit.sh: the WebKit server ended, or did not say in 60 s that it listens"; exit 1; }
shard="${LIVE_SHARD:-1/1}"
mapfile -t live < <(find "$root/scenarios" -name '*.jsonl' | LC_ALL=C sort | awk -v k="${shard%/*}" -v n="${shard#*/}" '(NR - 1) % n == k - 1')
others=1
[ "${shard%/*}" = 1 ] || others=
if [ -n "${LIVE_NAMES:-}" ]; then
  times="${LIVE_TIMES:-1}"
  [[ "$times" =~ ^([1-9][0-9]?|100)$ ]] || { echo "webkit.sh: LIVE_TIMES=$times is not 1 to 100" >&2; exit 2; }
  live=()
  for name in $LIVE_NAMES; do
    [[ "$name" =~ ^[a-z0-9_]+(/[a-z0-9_]+)+$ && -f "$root/scenarios/$name.jsonl" ]] || { echo "webkit.sh: $name is no scenario" >&2; exit 2; }
    for _ in $(seq "$times"); do live+=("$root/scenarios/$name.jsonl"); done
  done
  others= LIVE_RETRY=0
  export LIVE_RETRY
fi
code=0
export JUI_WEBKIT="ws://127.0.0.1:$port/" PLAYWRIGHT_CORE="$playwright/node_modules/playwright-core/index.mjs"
if [ -n "$others" ]; then for each in touch_field field_word password; do node --experimental-websocket "$here/${each}_test.mjs" "$cache/stage" "$cache/webkit-profile" "" || code=$?; done; fi
RING_CHECK="${built[0]}" node --experimental-websocket "$here/scenario_live.mjs" "$root" "$cache/stage" "$cache/webkit-profile" "" "${built[1]}" "${live[@]}" || code=$?
# A busy page, by mouse: a release that waits behind the hang, handed over before the timers that are due and after them (#1125).
if [ -n "$others" ]; then node --experimental-websocket "$here/busy_test.mjs" "$root" "$cache/stage" "$cache/webkit-profile" "" || code=$?; fi
exit "$code"
