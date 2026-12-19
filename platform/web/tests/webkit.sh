#!/usr/bin/env bash
# platform/web/tests/webkit.sh: the live scenarios' touch pass in Playwright's WebKit (#282), the closest headless stand-in for iOS Safari
# on Linux: WebKit's focus rules, touch-to-mouse compatibility events and inputmode handling, on a mobile context with touch. It stages
# the web build as run.sh does, starts the official Playwright image (pinned by digest) as a WebKit server on the host network, and plays
# the scenarios below through scenario_live.mjs (JUI_WEBKIT; webkit.mjs maps its DevTools calls to Playwright). WebKit has no WebGPU
# there, so the driver renders with WebGL2 on the main thread; digests must still equal native. A scenario with a step WebKit cannot take
# (a touch that moves, IME composition) is skipped with the reason; a wheel goes in as the driver's wheel record. Needs docker without
# sudo and Node 20.10 or later.
# JUI_WEB_CACHE and BUCK2 as in run.sh; WEBKIT_PORT (default 39334). Exit 0: every scenario played holds.
set -euo pipefail
image="mcr.microsoft.com/playwright:v1.66.1-noble@sha256:6e51ecafc37cbc4a35e851b5610767561f89e7f0de7d2e91032b74a24f854199"
version="1.66.1"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_WEB_CACHE:-$root/buck-out/jui-web}"
port="${WEBKIT_PORT:-39334}"
start=$SECONDS
JUI_WEB_STAGE_ONLY="$cache/stage.paths" "$here/run.sh"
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
live=()
for name in card checkbox choicepicker datetime icon image keyboard_reach layout list modal nested_focus preferences scrollbar slider tabs text textedit \
  textedit_ime textedit_pointer textedit_undo textfield textfield_long textfield_multiline theme_family touch_keyboard button ../demo/gallery ../demo/rows ../demo/till; do
  live+=("$root/scenarios/basic/$name.jsonl")
done
code=0
RING_CHECK="${built[0]}" JUI_WEBKIT="ws://127.0.0.1:$port/" PLAYWRIGHT_CORE="$playwright/node_modules/playwright-core/index.mjs" \
  node --experimental-websocket "$here/scenario_live.mjs" "$root" "$cache/stage" "$cache/webkit-profile" "" "${built[1]}" "${live[@]}" || code=$?
echo "webkit.sh: $((SECONDS - start)) s"
exit "$code"
