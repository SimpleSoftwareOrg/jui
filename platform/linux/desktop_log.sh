#!/usr/bin/env bash
# platform/linux/desktop_log.sh: checks the JUI_PROFILE=desktop log pool (#597) in jui-linux on Weston's X11 backend in Xvfb with
# Vulkan on lavapipe, and checks replay compatibility against the default jui-replay:
#   a. over the default caps and under the desktop ones: more than 256 lines (first reached with Home), a line longer than 256 bytes
#      kept whole, and a second log kept;
#   b. over the desktop caps: more than 8192 lines (oldest evicted and counted with "earlier lines dropped"), and a fifth log refused;
#   c. jui-replay (default caps) refuses the desktop recording with its "another build" log-profile message;
#   d. a recording made by the default build still replays with jui-replay.
# Needs weston (WESTON overrides), Xvfb (XVFB overrides), node and JUI_RENDER_CACHE; JUI_AGENT_PORT picks the port (default 8157).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
default_out="$cache/linux"
out="$cache/linux-desktop"
runtime="$out/runtime"
replays="$out/replays"
port="${JUI_AGENT_PORT:-8157}"

"$here/build.sh"
JUI_PROFILE=desktop "$here/build.sh"

mkdir -p "$runtime" "$replays" && chmod 700 "$runtime"
rm -f "$runtime/jui-desktop-log" "$runtime/jui-desktop-log.lock" "$out/xvfb.display" "$replays/"*
export XDG_RUNTIME_DIR="$runtime"

node - "$port" "$replays" > "$out/agent.log" 2>&1 <<'JS' &
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');

const port = Number(process.argv[2]);
const replaysDir = process.argv[3];
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const logCatalog = 'io.github.simplesoftwareorg.jui.log.v1';

const longLine = `LONG_${'x'.repeat(270)}_END`;
const append = (surfaceId, componentId, lines) => ({
  version: '1.0',
  juiAppendLog: { surfaceId, componentId, lines, clear: false },
});
const logView = (id, label, weight = 1) => ({
  id,
  '@catalogId': logCatalog,
  component: 'LogView',
  label,
  weight,
});
const create = (surfaceId) => ({
  version: '1.0',
  createSurface: { surfaceId, catalogId: basic },
});

function buildUnder() {
  const lines = [];
  for (let i = 1; i <= 299; i++) {
    lines.push(`a-${String(i).padStart(4, '0')}`);
  }
  lines.push(longLine);
  return [
    create('under'),
    {
      version: '1.0',
      updateComponents: {
        surfaceId: 'under',
        components: [
          { id: 'root', component: 'Column', children: ['log_one', 'log_two'] },
          logView('log_one', 'Primary log', 1),
          logView('log_two', 'Secondary log', 1),
        ],
      },
    },
    append('under', 'log_one', lines),
    append('under', 'log_two', ['second-log-entry']),
  ];
}

function buildOver() {
  const messages = [
    create('over'),
    {
      version: '1.0',
      updateComponents: {
        surfaceId: 'over',
        components: [
          { id: 'root', component: 'Column', children: ['log_one', 'others'] },
          logView('log_one', 'Big log', 2),
          { id: 'others', component: 'Row', weight: 1, children: ['log_two', 'log_three', 'log_four', 'log_five'] },
          logView('log_two', 'Log two', 1),
          logView('log_three', 'Log three', 1),
          logView('log_four', 'Log four', 1),
          logView('log_five', 'Log five', 1),
        ],
      },
    },
  ];
  for (let first = 1; first <= 8200; first += 500) {
    const batch = [];
    const last = Math.min(first + 499, 8200);
    for (let i = first; i <= last; i++) {
      batch.push(`d-${String(i).padStart(4, '0')}`);
    }
    messages.push(append('over', 'log_one', batch));
  }
  messages.push(append('over', 'log_two', ['l2-ok']));
  messages.push(append('over', 'log_three', ['l3-ok']));
  messages.push(append('over', 'log_four', ['l4-ok']));
  messages.push(append('over', 'log_five', ['l5-refused']));
  return messages;
}

function buildDefault() {
  return [
    create('def'),
    {
      version: '1.0',
      updateComponents: {
        surfaceId: 'def',
        components: [
          { id: 'root', component: 'Text', text: 'Default replay ready' },
        ],
      },
    },
  ];
}

const builders = {
  log_under: buildUnder,
  log_over: buildOver,
  log_default: buildDefault,
};
const transcripts = new Map();

function readBody(req, done) {
  const chunks = [];
  req.on('data', (chunk) => chunks.push(chunk));
  req.on('end', () => done(Buffer.concat(chunks)));
}

const server = http.createServer((req, res) => {
  const url = new URL(req.url, 'http://127.0.0.1');
  const stream = /^\/(\w+)\.jsonl$/.exec(url.pathname);
  const actions = /^\/(\w+)\/actions$/.exec(url.pathname);
  const replay = /^\/(\w+)\/replay$/.exec(url.pathname);
  if (req.method === 'GET' && stream && builders[stream[1]]) {
    const payload = builders[stream[1]]().map((m) => `${JSON.stringify(m)}\n`).join('');
    transcripts.set(stream[1], payload);
    res.writeHead(200, { 'content-type': 'application/jsonl' });
    res.end(payload);
    return;
  }
  if (req.method === 'POST' && actions && builders[actions[1]]) {
    readBody(req, (body) => {
      console.log(`action ${actions[1]}: ${body.toString('utf8').trim()}`);
      res.writeHead(200, { 'content-type': 'application/jsonl' });
      res.end('');
    });
    return;
  }
  if (req.method === 'POST' && replay && transcripts.has(replay[1])) {
    readBody(req, (body) => {
      const name = replay[1];
      fs.writeFileSync(path.join(replaysDir, `${name}.log`), body);
      fs.writeFileSync(path.join(replaysDir, `${name}.jsonl`), transcripts.get(name));
      console.log(`replay ${name}: ${body.length} bytes`);
      res.writeHead(200, { 'content-type': 'text/plain' });
      res.end('kept\n');
    });
    return;
  }
  res.writeHead(404);
  res.end('not found\n');
});

server.listen(port, '127.0.0.1', () => {
  console.log(`desktop log agent on http://127.0.0.1:${port}/`);
});
JS
agent=$!

"${XVFB:-Xvfb}" -displayfd 5 -nolisten tcp -screen 0 1024x768x24 5> "$out/xvfb.display" 2> "$out/xvfb.log" &
xserver=$!
compositor=""
cleanup() {
  for pid in "$compositor" "$agent" "$xserver"; do
    [ -z "$pid" ] || kill "$pid" 2> /dev/null || true
  done
}
trap cleanup EXIT

for _ in $(seq 50); do [ -s "$out/xvfb.display" ] && break; sleep 0.1; done
[ -s "$out/xvfb.display" ] || { echo "desktop_log: Xvfb did not start" >&2; cat "$out/xvfb.log" >&2; exit 1; }
printf '[shell]\npanel-position=none\n' > "$out/weston.ini"
DISPLAY=":$(cat "$out/xvfb.display")" "${WESTON:-weston}" --backend=x11 --use-pixman --socket=jui-desktop-log --width=1024 --height=768 \
  --config="$out/weston.ini" --idle-time=0 > "$out/weston.log" 2>&1 &
compositor=$!

for _ in $(seq 50); do [ -S "$runtime/jui-desktop-log" ] && grep -q "desktop log agent on" "$out/agent.log" && break; sleep 0.1; done
[ -S "$runtime/jui-desktop-log" ] || { echo "desktop_log: weston did not start" >&2; cat "$out/weston.log" >&2; exit 1; }
grep -q "desktop log agent on" "$out/agent.log" || { echo "desktop_log: agent did not start" >&2; cat "$out/agent.log" >&2; exit 1; }
export WAYLAND_DISPLAY=jui-desktop-log

long_line="LONG_$(printf 'x%.0s' $(seq 1 270))_END"
cat > "$out/under.script" <<EOF
wait second-log-entry
wait $long_line
key Tab
key Home
wait a-0001
quit
EOF

cat > "$out/over.script" <<'EOF'
wait 8 earlier lines dropped
wait l2-ok
wait l3-ok
wait l4-ok
key Tab
key Home
wait d-0009
quit
EOF

cat > "$out/default.script" <<'EOF'
wait Default replay ready
quit
EOF

run_case() {
  local binary="$1" name="$2"
  timeout 180 "$binary" --agent "http://127.0.0.1:$port/$name.jsonl" --actions "http://127.0.0.1:$port/$name/actions" \
    --replay-upload "http://127.0.0.1:$port/$name/replay" --script "$out/${name#log_}.script" 2> "$out/$name.log" \
    || { cat "$out/$name.log" >&2; echo "desktop_log: $name failed" >&2; exit 1; }
  grep -q "Vulkan on" "$out/$name.log" || { cat "$out/$name.log" >&2; echo "desktop_log: $name fell back from Vulkan" >&2; exit 1; }
  grep -E "^jui: (Vulkan|agent|[0-9]+ frames|replay ring)" "$out/$name.log"
}

run_case "$out/jui-linux" log_under
grep -q "refused 0," "$out/log_under.log" || { cat "$out/log_under.log" >&2; echo "desktop_log: 3a unexpectedly refused a record" >&2; exit 1; }
echo "desktop_log: 3a passed (>256 lines + Home, >256-byte line kept whole, 2nd log kept)"

run_case "$out/jui-linux" log_over
grep -q "refused 1," "$out/log_over.log" || { cat "$out/log_over.log" >&2; echo "desktop_log: 3b expected exactly 1 refusal for 5th log" >&2; exit 1; }
grep -q "action log_over:.*VALIDATION_FAILED" "$out/agent.log" || { cat "$out/agent.log" >&2; echo "desktop_log: 3b agent did not receive VALIDATION_FAILED for 5th log" >&2; exit 1; }
echo "desktop_log: 3b passed (>8192 lines evicted and counted, 5th log refused)"

replay_code=0
"$default_out/jui-replay" --replay "$replays/log_under.log" --session "$replays/log_under.jsonl" 2> "$out/replay_desktop.log" || replay_code=$?
cat "$out/replay_desktop.log"
[ "$replay_code" -ne 0 ] || { echo "desktop_log: 3c jui-replay accepted a desktop recording" >&2; exit 1; }
grep -q "another build (the log profile may differ)" "$out/replay_desktop.log" || { echo "desktop_log: 3c missing log profile message" >&2; exit 1; }
echo "desktop_log: 3c passed (jui-replay refused desktop recording with log profile message)"

run_case "$default_out/jui-linux" log_default
"$default_out/jui-replay" --replay "$replays/log_default.log" --session "$replays/log_default.jsonl" 2> "$out/replay_default.log" \
  || { cat "$out/replay_default.log" >&2; echo "desktop_log: 3d default recording failed to replay" >&2; exit 1; }
cat "$out/replay_default.log"
grep -qE "^jui: replay same after [1-9][0-9]* frames" "$out/replay_default.log" || { echo "desktop_log: 3d default replay did not report same" >&2; exit 1; }
echo "desktop_log: 3d passed (default recording still replays)"
