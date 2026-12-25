#!/usr/bin/env bash
# platform/linux/skeleton.sh: checks the Unix-socket stub server (tools/stub/server.mjs) and runs platform/linux/skeleton.script
# against it in jui-linux on the Wayland compositor that platform/linux/smoke.sh started. Then `tap` (#1184): it waits for a button that is
# enabled 300 ms after it appears, and for one that stays disabled the script fails at the tap's line and says so (after its 30 s).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
out="${1:-${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}/linux}"
tmp="$(mktemp -d)"
sock="$tmp/skeleton.sock"
stub=""
cleanup() {
  if [ -n "$stub" ]; then
    kill -TERM "$stub" 2> /dev/null || true
    for _ in $(seq 200); do kill -0 "$stub" 2> /dev/null || break; sleep 0.1; done
    kill -KILL "$stub" 2> /dev/null || true
    wait "$stub" 2> /dev/null || true
  fi
  rm -rf "$tmp"
}
trap cleanup EXIT

start_stub() {
  rm -f "$sock" "$tmp/stub.out" "$tmp/stub.log"
  node "$root/tools/stub/server.mjs" "$sock" "$@" > "$tmp/stub.out" 2> "$tmp/stub.log" &
  stub=$!
  for _ in $(seq 200); do [ -S "$sock" ] && [ -s "$tmp/stub.out" ] && break; sleep 0.1; done
  [ -S "$sock" ] || { echo "skeleton: stub socket did not appear" >&2; cat "$tmp/stub.log" >&2; exit 1; }
  local printed mode
  printed="$(cat "$tmp/stub.out")"
  [ "$printed" = "$sock" ] || { echo "skeleton: stub printed '$printed', expected '$sock'" >&2; exit 1; }
  mode="$(stat -c '%a' "$sock")"
  [ "$mode" = "600" ] || { echo "skeleton: stub socket mode is $mode, expected 600" >&2; exit 1; }
}

stop_stub() {
  local code=0 exited=0
  kill -TERM "$stub"
  for _ in $(seq 200); do
    if ! kill -0 "$stub" 2> /dev/null; then exited=1; break; fi
    sleep 0.1
  done
  if [ "$exited" -eq 0 ]; then
    kill -KILL "$stub" 2> /dev/null || true
    wait "$stub" 2> /dev/null || true
    stub=""
    echo "skeleton: stub did not exit on SIGTERM" >&2
    cat "$tmp/stub.log" >&2
    exit 1
  fi
  wait "$stub" || code=$?
  stub=""
  [ "$code" -eq 0 ] || { echo "skeleton: stub exited with $code on SIGTERM, expected 0" >&2; cat "$tmp/stub.log" >&2; exit 1; }
  [ ! -e "$sock" ] || { echo "skeleton: stub left socket behind after SIGTERM" >&2; exit 1; }
}

start_stub
stop_stub
echo "skeleton: SIGTERM exit 0 and socket removed"

start_stub --close-after 2
code=0
timeout 25 "$out/jui-linux" --connect "unix:$sock" --exit-on-disconnect --script "$here/skeleton.script" 2> "$out/skeleton.log" \
  || code=$?
if [ "$code" -ne 4 ]; then
  cat "$out/skeleton.log" >&2
  cat "$tmp/stub.log" >&2
  echo "skeleton: jui-linux exited $code, expected 4 after the stub closed" >&2
  exit 1
fi
grep -E "^jui: (Vulkan|agent|[0-9]+ frames)" "$out/skeleton.log"
adds="$(grep -c '^stub: add -> ' "$tmp/stub.log" || true)"
[ "$adds" = "2" ] || { echo "skeleton: stub recorded $adds add actions, expected 2" >&2; cat "$tmp/stub.log" >&2; exit 1; }
closes="$(grep -c '^stub: closing after 2 adds$' "$tmp/stub.log" || true)"
[ "$closes" = "1" ] || { echo "skeleton: stub recorded $closes close lines, expected 1" >&2; cat "$tmp/stub.log" >&2; exit 1; }
stop_stub
echo "skeleton: ok (stub closed, jui-linux exited 4)"

tap_run() { # tap_run ENABLE_AFTER_MS EXPECTED_CODE: a script that taps the button as soon as it is there, its stderr in tap.log
  local code=0
  start_stub --enable-after "$1"
  printf 'wait Add\ntap Add\nanswered\nwait Count: 1\n' > "$tmp/tap.script"
  timeout 60 "$out/jui-linux" --connect "unix:$sock" --script "$tmp/tap.script" 2> "$out/tap.log" || code=$?
  [ "$code" -eq "$2" ] || { cat "$out/tap.log" >&2; echo "skeleton: the tap on a button enabled after $1 ms exited $code, expected $2" >&2; exit 1; }
  adds="$(grep -c '^stub: add -> ' "$tmp/stub.log" || true)"
  stop_stub
}

tap_run 300 0
[ "$adds" = "1" ] || { echo "skeleton: the late button sent $adds adds, expected 1" >&2; exit 1; }
tap_run 600000 1
[ "$adds" = "0" ] || { echo "skeleton: the disabled button sent $adds adds, expected 0" >&2; exit 1; }
grep -qF 'script: line 2: tap Add: timed out, Add is there but disabled' "$out/tap.log" || { cat "$out/tap.log" >&2; echo "skeleton: the tap did not say that the button is disabled" >&2; exit 1; }
echo "skeleton: ok (a tap waits for a disabled button, and says when it stays disabled)"
