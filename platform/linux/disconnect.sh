#!/usr/bin/env bash
set -euo pipefail

cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
app_bin="$cache/linux/jui-linux"
[ -x "$app_bin" ] || { echo "disconnect: missing $app_bin" >&2; exit 1; }

promised_stop_ms=1000
stop_limit_ms=1500

workdir="$(mktemp -d)"
longest_sock="$workdir/reconnect.sock"
if [ "${#longest_sock}" -gt 107 ]; then
  rm -rf "$workdir"
  workdir="$(mktemp -d /tmp/jui-dc.XXXXXX)"
fi

pids=()

track_pid() {
  pids+=("$1")
}

cleanup() {
  local pid
  for pid in "${pids[@]+"${pids[@]}"}"; do
    if [ -n "$pid" ] && kill -0 "$pid" 2> /dev/null; then
      kill -KILL "$pid" 2> /dev/null || true
    fi
    wait "$pid" 2> /dev/null || true
  done
  rm -rf "$workdir"
}
trap cleanup EXIT

start_server() {
  local mode="$1"
  local sock="$2"
  local ready_file="$3"
  local accept_file="$4"
  rm -f "$sock" "$ready_file" "$accept_file"
  python3 -I - "$sock" "$mode" "$ready_file" "$accept_file" <<'PY' &
import os, socket, sys, time

sock_path, mode, ready_file, accept_file = sys.argv[1:5]
surface = (
    b'{"version":"1.0","createSurface":{"surfaceId":"main","components":['
    b'{"id":"root","component":"Column","children":["title"]},'
    b'{"id":"title","component":"Text","text":"Ready"}]}}\n'
)

server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
server.settimeout(10.0)
server.bind(sock_path)
server.listen(1)
with open(ready_file, "w") as handle:
    handle.write("ready\n")
try:
    conn, _ = server.accept()
except socket.timeout:
    server.close()
    sys.exit(1)

conn.settimeout(10.0)
conn.sendall(surface)
with open(accept_file, "w") as handle:
    handle.write("accepted\n")

if mode == "close":
    time.sleep(0.3)
    conn.close()
    server.close()
    sys.exit(0)

deadline = time.monotonic() + 15.0
while time.monotonic() < deadline:
    try:
        chunk = conn.recv(4096)
        if not chunk:
            break
    except socket.timeout:
        break
    except OSError:
        break
conn.close()
server.close()
PY
  server_pid=$!
  track_pid "$server_pid"
}

start_http_server() {
  local mode="$1"
  local port_file="$2"
  local accept_file="$3"
  local replay_file="${4:-}"
  rm -f "$port_file" "$accept_file"
  if [ -n "$replay_file" ]; then
    rm -f "$replay_file"
  fi
  python3 -I - "$mode" "$port_file" "$accept_file" "$replay_file" <<'PY' &
import socket, sys, threading, time

mode, port_file, accept_file, replay_file = sys.argv[1:5]
surface = (
    b'{"version":"1.0","createSurface":{"surfaceId":"main","components":['
    b'{"id":"root","component":"Column","children":["title"]},'
    b'{"id":"title","component":"Text","text":"Ready"}]}}\n'
)

server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
server.bind(("127.0.0.1", 0))
server.listen(8)
port = server.getsockname()[1]
with open(port_file, "w") as handle:
    handle.write(f"{port}\n")

held = []
stop_at = time.monotonic() + 20.0

def handle(conn):
    conn.settimeout(5.0)
    try:
        head = b""
        while b"\r\n\r\n" not in head and len(head) < 8192:
            chunk = conn.recv(4096)
            if not chunk:
                conn.close()
                return
            head += chunk
        if head.startswith(b"GET "):
            extra = b"Content-Length: 999999\r\n" if mode == "close" else b"Connection: keep-alive\r\n"
            response = (
                b"HTTP/1.1 200 OK\r\n"
                b"Content-Type: application/x-ndjson\r\n"
                + extra
                + b"\r\n"
            ) + surface
            conn.sendall(response)
            with open(accept_file, "w") as flag:
                flag.write("accepted\n")
            if mode == "close":
                time.sleep(0.2)
                return
        elif head.startswith(b"POST ") and b"/replay" in head.split(b"\r\n", 1)[0]:
            if replay_file:
                with open(replay_file, "w") as flag:
                    flag.write("replay\n")
        held.append(conn)
        while time.monotonic() < stop_at:
            time.sleep(0.1)
    except OSError:
        pass
    finally:
        conn.close()

server.settimeout(0.5)
while time.monotonic() < stop_at:
    try:
        conn, _ = server.accept()
    except socket.timeout:
        continue
    except OSError:
        break
    threading.Thread(target=handle, args=(conn,), daemon=True).start()
server.close()
PY
  server_pid=$!
  track_pid "$server_pid"
}

wait_for_file() {
  local path="$1"
  local limit_tenths="$2"
  local label="$3"
  local step=0
  while [ "$step" -lt "$limit_tenths" ]; do
    [ -s "$path" ] && return 0
    sleep 0.1
    step=$((step + 1))
  done
  echo "disconnect: timed out waiting for $label" >&2
  return 1
}

wait_for_exit() {
  local pid="$1"
  local limit_ms="$2"
  local start_ns now_ns elapsed_ms
  start_ns="$(date +%s%N)"
  while kill -0 "$pid" 2> /dev/null; do
    now_ns="$(date +%s%N)"
    elapsed_ms=$(( (now_ns - start_ns) / 1000000 ))
    if [ "$elapsed_ms" -ge "$limit_ms" ]; then
      return 124
    fi
    sleep 0.02
  done
  wait "$pid"
}

stop_server() {
  local pid="$1"
  kill -TERM "$pid" 2> /dev/null || true
  wait_for_exit "$pid" 2000 || true
}

run_case_a() {
  local sock="$workdir/close.sock"
  local ready="$workdir/close.ready"
  local accepted="$workdir/close.accepted"
  local log="$workdir/close.log"
  local server_pid app_pid code=0
  start_server close "$sock" "$ready" "$accepted"
  wait_for_file "$ready" 50 "case (a) server ready"
  "$app_bin" --connect "unix:$sock" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" 100 "case (a) server accept"
  wait_for_exit "$app_pid" 10000 || code=$?
  wait_for_exit "$server_pid" 5000 || true
  if [ "$code" -ne 4 ]; then
    echo "disconnect: case (a) expected exit code 4, got $code" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (a) server disconnect exited 4"
}

run_case_b() {
  local sock="$workdir/term.sock"
  local ready="$workdir/term.ready"
  local accepted="$workdir/term.accepted"
  local log="$workdir/term.log"
  local server_pid app_pid started_ms finished_ms elapsed_ms code=0
  start_server hold "$sock" "$ready" "$accepted"
  wait_for_file "$ready" 50 "case (b) server ready"
  "$app_bin" --connect "unix:$sock" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" 100 "case (b) server accept"
  sleep 0.2
  started_ms="$(date +%s%3N)"
  kill -TERM "$app_pid"
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  finished_ms="$(date +%s%3N)"
  stop_server "$server_pid"
  elapsed_ms=$((finished_ms - started_ms))
  if [ "$code" -ne 0 ]; then
    echo "disconnect: case (b) expected exit code 0 within ${stop_limit_ms}ms (promise ${promised_stop_ms}ms), got $code after ${elapsed_ms}ms" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (b) SIGTERM exited 0 in ${elapsed_ms}ms (limit ${stop_limit_ms}ms, promise ${promised_stop_ms}ms)"
}

run_case_c() {
  local sock="$workdir/missing.sock"
  local log="$workdir/missing.log"
  local code=0
  timeout 10 "$app_bin" --connect "unix:$sock" --exit-on-disconnect > /dev/null 2> "$log" || code=$?
  if [ "$code" -ne 3 ]; then
    echo "disconnect: case (c) expected exit code 3, got $code" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (c) missing server exited 3"
}

run_case_d() {
  local port_file="$workdir/http.port"
  local accepted="$workdir/http.accepted"
  local log="$workdir/http.log"
  local server_pid app_pid port started_ms finished_ms elapsed_ms code=0
  start_http_server hold "$port_file" "$accepted"
  wait_for_file "$port_file" 50 "case (d) HTTP server ready"
  port="$(cat "$port_file")"
  "$app_bin" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" 100 "case (d) HTTP server accept"
  sleep 0.2
  started_ms="$(date +%s%3N)"
  kill -TERM "$app_pid"
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  finished_ms="$(date +%s%3N)"
  stop_server "$server_pid"
  elapsed_ms=$((finished_ms - started_ms))
  if [ "$code" -ne 0 ]; then
    echo "disconnect: case (d) expected exit code 0 within ${stop_limit_ms}ms (promise ${promised_stop_ms}ms), got $code after ${elapsed_ms}ms" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (d) HTTP --agent SIGTERM exited 0 in ${elapsed_ms}ms (limit ${stop_limit_ms}ms, promise ${promised_stop_ms}ms)"
}

run_case_e() {
  local sock="$workdir/start.sock"
  local ready="$workdir/start.ready"
  local accepted="$workdir/start.accepted"
  local log="$workdir/start.log"
  local server_pid app_pid started_ms finished_ms elapsed_ms code=0
  start_server hold "$sock" "$ready" "$accepted"
  wait_for_file "$ready" 50 "case (e) server ready"
  "$app_bin" --connect "unix:$sock" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  sleep 0.05
  started_ms="$(date +%s%3N)"
  kill -TERM "$app_pid" 2> /dev/null || true
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  finished_ms="$(date +%s%3N)"
  stop_server "$server_pid"
  elapsed_ms=$((finished_ms - started_ms))
  if [ "$code" -ne 0 ]; then
    echo "disconnect: case (e) expected exit code 0 within ${stop_limit_ms}ms (promise ${promised_stop_ms}ms), got $code after ${elapsed_ms}ms" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (e) SIGTERM 50 ms after launch exited 0 in ${elapsed_ms}ms (limit ${stop_limit_ms}ms, promise ${promised_stop_ms}ms)"
}

run_case_f() {
  local port_file="$workdir/replay.port"
  local accepted="$workdir/replay.accepted"
  local replay_seen="$workdir/replay.seen"
  local log="$workdir/replay.log"
  local server_pid app_pid port started_ms finished_ms elapsed_ms code=0
  start_http_server hold "$port_file" "$accepted" "$replay_seen"
  wait_for_file "$port_file" 50 "case (f) HTTP server ready"
  port="$(cat "$port_file")"
  "$app_bin" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" 100 "case (f) HTTP server accept"
  sleep 0.2
  kill -USR1 "$app_pid"
  wait_for_file "$replay_seen" 100 "case (f) replay upload seen"
  started_ms="$(date +%s%3N)"
  kill -TERM "$app_pid"
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  finished_ms="$(date +%s%3N)"
  stop_server "$server_pid"
  elapsed_ms=$((finished_ms - started_ms))
  if [ "$code" -ne 0 ]; then
    echo "disconnect: case (f) expected exit code 0 within ${stop_limit_ms}ms (promise ${promised_stop_ms}ms), got $code after ${elapsed_ms}ms" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (f) SIGTERM during replay upload exited 0 in ${elapsed_ms}ms (limit ${stop_limit_ms}ms, promise ${promised_stop_ms}ms)"
}

run_case_g() {
  local sock="$workdir/combo.sock"
  local log="$workdir/combo.log"
  local code=0
  timeout 10 "$app_bin" --connect "unix:$sock" --agent "http://127.0.0.1:8040/gallery.jsonl" > /dev/null 2> "$log" || code=$?
  if [ "$code" -ne 2 ]; then
    echo "disconnect: case (g) --connect with --agent expected exit code 2, got $code" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  code=0
  timeout 10 "$app_bin" --connect "unix:$sock" --actions "http://127.0.0.1:8040/gallery/actions" > /dev/null 2> "$log" || code=$?
  if [ "$code" -ne 2 ]; then
    echo "disconnect: case (g) --connect with --actions expected exit code 2, got $code" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (g) conflicting --connect flags exited 2"
}

run_case_h() {
  local sock="$workdir/reconnect.sock"
  local ready="$workdir/reconnect.ready"
  local accepted="$workdir/reconnect.accepted"
  local log="$workdir/reconnect.log"
  local server_pid app_pid started_ms finished_ms elapsed_ms code=0
  start_server close "$sock" "$ready" "$accepted"
  wait_for_file "$ready" 50 "case (h) server ready"
  "$app_bin" --connect "unix:$sock" > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" 100 "case (h) server accept"
  wait_for_exit "$server_pid" 5000 || true
  sleep 2
  if ! kill -0 "$app_pid" 2> /dev/null; then
    wait "$app_pid" || code=$?
    echo "disconnect: case (h) app exited early without --exit-on-disconnect (code $code)" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  started_ms="$(date +%s%3N)"
  kill -TERM "$app_pid"
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  finished_ms="$(date +%s%3N)"
  elapsed_ms=$((finished_ms - started_ms))
  if [ "$code" -ne 0 ]; then
    echo "disconnect: case (h) expected exit code 0 within ${stop_limit_ms}ms (promise ${promised_stop_ms}ms), got $code after ${elapsed_ms}ms" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (h) reconnecting app stayed up 2s, SIGTERM exited 0 in ${elapsed_ms}ms (limit ${stop_limit_ms}ms, promise ${promised_stop_ms}ms)"
}

run_case_i() {
  local port_file="$workdir/teardown.port"
  local accepted="$workdir/teardown.accepted"
  local replay_seen="$workdir/teardown.replay"
  local log="$workdir/teardown.log"
  local server_pid app_pid port started_ms finished_ms elapsed_ms code=0
  start_http_server close "$port_file" "$accepted" "$replay_seen"
  wait_for_file "$port_file" 50 "case (i) HTTP server ready"
  port="$(cat "$port_file")"
  "$app_bin" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" 100 "case (i) HTTP server accept"
  wait_for_file "$replay_seen" 100 "case (i) teardown replay upload seen"
  started_ms="$(date +%s%3N)"
  kill -TERM "$app_pid"
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  finished_ms="$(date +%s%3N)"
  stop_server "$server_pid"
  elapsed_ms=$((finished_ms - started_ms))
  if [ "$code" -ne 4 ]; then
    echo "disconnect: case (i) expected exit code 4 within ${stop_limit_ms}ms (promise ${promised_stop_ms}ms), got $code after ${elapsed_ms}ms" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (i) SIGTERM during teardown after disconnect exited 4 in ${elapsed_ms}ms (limit ${stop_limit_ms}ms, promise ${promised_stop_ms}ms)"
}

run_case_a
run_case_b
run_case_c
run_case_d
run_case_e
run_case_f
run_case_g
run_case_h
run_case_i