#!/usr/bin/env bash
# platform/web/tests/webkit.sh: the live scenarios' touch pass in Playwright's WebKit (#282), the closest headless stand-in for iOS Safari
# on Linux: WebKit's focus rules, touch-to-mouse compatibility events and inputmode handling, on a mobile context with touch. It stages
# the web build as run.sh does, starts the official Playwright image (pinned by digest) as a WebKit server on the host network, and plays
# every scenario under scenarios/ through scenario_live.mjs (JUI_WEBKIT; webkit.mjs maps its DevTools calls to Playwright). WebKit has no WebGPU
# there, so the driver renders with WebGL2 on the main thread; digests must still equal native. A scenario with a step WebKit cannot take
# (a finger that moves or is cancelled, IME composition) is skipped with the reason; a wheel goes in as the driver's wheel record. live_excluded.tsv names
# the scenarios that fail here (pass webkit), which must still fail. The first shard also plays touch_field_test.mjs (#290) and
# password_test.mjs (#1225). Needs docker without sudo and Node 20.10 or later.
# LIVE_SHARD=K/N as in run.sh (nightly.yml runs the shards side by side). JUI_WEB_CACHE and BUCK2 as in run.sh; WEBKIT_PORT (default 39334). Exit 0: every scenario played holds.
set -euo pipefail
image="mcr.microsoft.com/playwright:v1.66.1-noble@sha256:6e51ecafc37cbc4a35e851b5610767561f89e7f0de7d2e91032b74a24f854199"
version="1.66.1"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_WEB_CACHE:-$root/buck-out/jui-web}"
port="${WEBKIT_PORT:-39334}"
start=$SECONDS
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
for _ in $(seq 60); do docker logs "$server" 2>&1 | grep -q Listening && break; sleep 1; done
shard="${LIVE_SHARD:-1/1}"
mapfile -t live < <(find "$root/scenarios" -name '*.jsonl' | LC_ALL=C sort | awk -v k="${shard%/*}" -v n="${shard#*/}" '(NR - 1) % n == k - 1')
code=0
export JUI_WEBKIT="ws://127.0.0.1:$port/" PLAYWRIGHT_CORE="$playwright/node_modules/playwright-core/index.mjs"
if [ "${shard%/*}" = 1 ]; then for each in touch_field password; do node --experimental-websocket "$here/${each}_test.mjs" "$cache/stage" "$cache/webkit-profile" "" || code=$?; done; fi
RING_CHECK="${built[0]}" node --experimental-websocket "$here/scenario_live.mjs" "$root" "$cache/stage" "$cache/webkit-profile" "" "${built[1]}" "${live[@]}" || code=$?
# A busy page, by mouse: does WebKit hand over a waiting release before the timers that are due (#1125)?
if [ "${shard%/*}" = 1 ]; then node --experimental-websocket "$here/busy_test.mjs" "$root" "$cache/stage" "$cache/webkit-profile" "" || code=$?; fi
echo "webkit.sh: $((SECONDS - start)) s"
exit "$code"
