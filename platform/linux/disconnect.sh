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

wait_for_file() { # PATH LABEL: up to 20 s
  local path="$1"
  local label="$2"
  local step=0
  while [ "$step" -lt 200 ]; do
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

# Until the app catches SIGTERM: before install_signals() the signal ends it (143), and how long its launch takes is the machine's affair.
wait_for_handler() {
  local pid="$1"
  local label="$2"
  local key value end
  end=$(($(date +%s%3N) + 20000))
  while [ "$(date +%s%3N)" -lt "$end" ]; do
    while read -r key value; do
      [ "$key" != "SigCgt:" ] || { [ $((16#$value & 0x4000)) -eq 0 ] || return 0; break; }
    done 2> /dev/null < "/proc/$pid/status" || true
    sleep 0.005
  done
  echo "disconnect: $label: no SIGTERM handler after 20 s" >&2
  return 1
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
  wait_for_file "$ready" "case (a) server ready"
  "$app_bin" --connect "unix:$sock" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" "case (a) server accept"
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
  wait_for_file "$ready" "case (b) server ready"
  "$app_bin" --connect "unix:$sock" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" "case (b) server accept"
  local ignored step
  for (( step = 0; step < 4000; step++ )); do
    ignored="$(awk '$1 == "SigIgn:" { print $2 }' "/proc/$app_pid/status")"
    [ $(( 16#$ignored & 0x1000 )) -eq 0 ] || break
    sleep 0.005
  done
  if [ $(( 16#$ignored & 0x1000 )) -eq 0 ]; then
    echo "disconnect: case (b) SIGPIPE is not ignored (SigIgn $ignored)" >&2
    cat "$log" >&2 || true
    exit 1
  fi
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
  wait_for_file "$port_file" "case (d) HTTP server ready"
  port="$(cat "$port_file")"
  "$app_bin" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" --replay-upload "http://127.0.0.1:$port/gallery/replay" > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" "case (d) HTTP server accept"
  wait_for_handler "$app_pid" "case (d)" || { cat "$log" >&2 || true; exit 1; }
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
  wait_for_file "$ready" "case (e) server ready"
  "$app_bin" --connect "unix:$sock" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_handler "$app_pid" "case (e)" || { cat "$log" >&2 || true; exit 1; }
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
  echo "disconnect: case (e) SIGTERM as soon as it is caught exited 0 in ${elapsed_ms}ms (limit ${stop_limit_ms}ms, promise ${promised_stop_ms}ms)"
}

run_case_f() {
  local port_file="$workdir/replay.port"
  local accepted="$workdir/replay.accepted"
  local replay_seen="$workdir/replay.seen"
  local log="$workdir/replay.log"
  local server_pid app_pid port started_ms finished_ms elapsed_ms code=0
  start_http_server hold "$port_file" "$accepted" "$replay_seen"
  wait_for_file "$port_file" "case (f) HTTP server ready"
  port="$(cat "$port_file")"
  "$app_bin" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" --replay-upload "http://127.0.0.1:$port/gallery/replay" > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" "case (f) HTTP server accept"
  wait_for_handler "$app_pid" "case (f)" || { cat "$log" >&2 || true; exit 1; }
  kill -USR1 "$app_pid"
  wait_for_file "$replay_seen" "case (f) replay upload seen"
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
  wait_for_file "$ready" "case (h) server ready"
  "$app_bin" --connect "unix:$sock" > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" "case (h) server accept"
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
  wait_for_file "$port_file" "case (i) HTTP server ready"
  port="$(cat "$port_file")"
  "$app_bin" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" --replay-upload "http://127.0.0.1:$port/gallery/replay" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" "case (i) HTTP server accept"
  wait_for_file "$replay_seen" "case (i) teardown replay upload seen"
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

run_case_k() {
  local signal="$1"
  local port_file="$workdir/$signal.port"
  local accepted="$workdir/$signal.accepted"
  local replay_seen="$workdir/$signal.replay"
  local log="$workdir/$signal.log"
  local reset='import os, signal, sys; [signal.signal(number, signal.SIG_DFL) for number in (signal.SIGINT, signal.SIGHUP, signal.SIGPIPE)]; os.execv(sys.argv[1], sys.argv[1:])'
  local server_pid app_pid port started_ms finished_ms elapsed_ms code=0
  start_http_server hold "$port_file" "$accepted" "$replay_seen"
  wait_for_file "$port_file" "case (k) SIG$signal HTTP server ready"
  port="$(cat "$port_file")"
  python3 -I -c "$reset" "$app_bin" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" --replay-upload "http://127.0.0.1:$port/gallery/replay" > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" "case (k) SIG$signal HTTP server accept"
  sleep 0.2
  started_ms="$(date +%s%3N)"
  kill -"$signal" "$app_pid"
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  finished_ms="$(date +%s%3N)"
  stop_server "$server_pid"
  elapsed_ms=$((finished_ms - started_ms))
  if [ "$code" -ne 0 ] || [ -s "$replay_seen" ] || ! grep -qx "jui: replay upload skipped (SIG$signal)" "$log"; then
    echo "disconnect: case (k) SIG$signal expected exit code 0 within ${stop_limit_ms}ms, no replay upload and the skip line, got $code after ${elapsed_ms}ms" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (k) SIG$signal exited 0 in ${elapsed_ms}ms without a replay upload (limit ${stop_limit_ms}ms, promise ${promised_stop_ms}ms)"
}

run_case_l() {
  local sock="$workdir/ignored.sock"
  local ready="$workdir/ignored.ready"
  local accepted="$workdir/ignored.accepted"
  local log="$workdir/ignored.log"
  local server_pid app_pid code=0
  start_server hold "$sock" "$ready" "$accepted"
  wait_for_file "$ready" "case (l) server ready"
  "$app_bin" --connect "unix:$sock" --exit-on-disconnect > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file "$accepted" "case (l) server accept"
  sleep 0.2
  kill -INT "$app_pid"
  sleep 0.5
  if ! kill -0 "$app_pid" 2> /dev/null; then
    wait "$app_pid" || code=$?
    echo "disconnect: case (l) a SIGINT ignored at launch ended the app (code $code)" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  kill -TERM "$app_pid"
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  stop_server "$server_pid"
  if [ "$code" -ne 0 ]; then
    echo "disconnect: case (l) SIGTERM after an ignored SIGINT expected exit code 0, got $code" >&2
    cat "$log" >&2 || true
    exit 1
  fi
  echo "disconnect: case (l) SIGINT ignored at launch stayed ignored, SIGTERM exited 0"
}

run_case_k INT
run_case_k HUP
run_case_l

run_case_j() {
  local sock="$workdir/bar.sock"
  local ready="$workdir/bar.ready"
  local accepted="$workdir/bar.accepted"
  local second_ready="$workdir/bar2.ready"
  local second_accepted="$workdir/bar2.accepted"
  local script="$workdir/bar.script"
  local down_shot="$workdir/bar-down.ppm"
  local up_shot="$workdir/bar-up.ppm"
  local log="$workdir/bar.log"
  local server_log="$workdir/bar-server.log"
  local server2_log="$workdir/bar-server2.log"
  local term_log="$workdir/bar-term.log"
  local term_server_log="$workdir/bar-term-server.log"
  local server_pid app_pid started_ms finished_ms elapsed_ms code=0

  dump_logs() {
    echo "--- app stderr tail ($1) ---" >&2
    tail -n 40 "$1" >&2 || true
    echo "--- server log tail ($2) ---" >&2
    tail -n 40 "$2" >&2 || true
    if [ "$2" != "$server_log" ]; then
      echo "--- first server log tail ($server_log) ---" >&2
      tail -n 40 "$server_log" >&2 || true
    fi
  }

  wait_for_file_logs() {
    local path="$1"
    local tries="$2"
    local label="$3"
    local app_log="$4"
    local srv_log="$5"
    local count=0
    while [ ! -s "$path" ]; do
      if [ "$count" -ge "$tries" ]; then
        echo "disconnect: timed out waiting for $label" >&2
        dump_logs "$app_log" "$srv_log"
        exit 1
      fi
      sleep 0.05
      count=$((count + 1))
    done
  }

  start_v1_server() {
    local mode="$1"
    local path="$2"
    local ready_file="$3"
    local accept_file="$4"
    local text="$5"
    local srv_log="$6"
    local extra_lines="${7:-0}"
    rm -f "$path" "$ready_file" "$accept_file" "$srv_log"
    python3 -I - "$path" "$mode" "$ready_file" "$accept_file" "$text" "$extra_lines" > "$srv_log" 2>&1 <<'PY' &
import json, socket, sys, time

sock_path, mode, ready_file, accept_file, text, extra_lines = sys.argv[1:7]
if int(extra_lines) > 0:
    count = int(extra_lines)
    ids = [f"line{index}" for index in range(count + 1)]
    components = [{"id": "root", "component": "Column", "children": ids}, {"id": "line0", "component": "Text", "text": text}]
    components += [{"id": f"line{index}", "component": "Text", "text": f"Row {index}"} for index in range(1, count + 1)]
else:
    components = [{"id": "root", "component": "Text", "text": text}]
surface = (
    json.dumps({
        "version": "1.0",
        "createSurface": {
            "surfaceId": "main",
            "catalogId": "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json",
        },
    })
    + "\n"
    + json.dumps({
        "version": "1.0",
        "updateComponents": {
            "surfaceId": "main",
            "components": components,
        },
    })
    + "\n"
).encode()

server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
server.settimeout(10.0)
server.bind(sock_path)
server.listen(1)
print(f"listening on {sock_path} mode={mode} text={text}", flush=True)
with open(ready_file, "w") as handle:
    handle.write("ready\n")
try:
    conn, _ = server.accept()
except socket.timeout:
    print("accept timed out", flush=True)
    server.close()
    sys.exit(1)
conn.settimeout(10.0)
conn.sendall(surface)
print(f"sent surface text={text}", flush=True)
with open(accept_file, "w") as handle:
    handle.write("accepted\n")
if mode == "close":
    time.sleep(0.3)
    print("closing connection", flush=True)
    conn.close()
    server.close()
    sys.exit(0)
deadline = time.monotonic() + 10.0
while time.monotonic() < deadline:
    try:
        if not conn.recv(4096):
            break
    except (socket.timeout, OSError):
        break
print("done", flush=True)
conn.close()
server.close()
PY
    server_pid=$!
    track_pid "$server_pid"
  }

  cat > "$script" <<EOF
wait Ready
wait Disconnected
shot $down_shot
wait Reconnected
shot $up_shot
EOF
  start_v1_server close "$sock" "$ready" "$accepted" "Ready" "$server_log" 10
  wait_for_file_logs "$ready" 200 "case (j) first server ready" "$log" "$server_log"
  "$app_bin" --connect "unix:$sock" --script "$script" > /dev/null 2> "$log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file_logs "$accepted" 200 "case (j) first server accept" "$log" "$server_log"
  wait_for_file_logs "$down_shot" 200 "case (j) disconnected screenshot" "$log" "$server_log"
  wait_for_exit "$server_pid" 5000 || true
  start_v1_server hold "$sock" "$second_ready" "$second_accepted" "Reconnected" "$server2_log"
  wait_for_file_logs "$second_ready" 200 "case (j) second server ready" "$log" "$server2_log"
  wait_for_file_logs "$second_accepted" 200 "case (j) second server accept" "$log" "$server2_log"
  wait_for_exit "$app_pid" 10000 || code=$?
  stop_server "$server_pid"
  if [ "$code" -ne 0 ]; then
    echo "disconnect: case (j) script run expected exit code 0, got $code" >&2
    dump_logs "$log" "$server2_log"
    exit 1
  fi
  if ! python3 -I - "$down_shot" "$up_shot" "$log" <<'PY'
import re, sys

def read_ppm(path):
    raw = open(path, "rb").read()
    head, pixels = raw.split(b"\n", 1)
    _, width, height, _ = head.decode().split()
    return int(width), int(height), pixels

def read_scale(log_path):
    text = open(log_path, "r", errors="replace").read()
    match = re.search(r"at (\d+)/120,", text)
    if not match:
        sys.stderr.write("disconnect: case (j) missing scale in app log\n")
        sys.exit(1)
    return int(match.group(1))

def is_fill(r, g, b):
    return abs(r - 255) <= 6 and abs(g - 241) <= 6 and abs(b - 184) <= 6

def is_ink(r, g, b):
    return r < 120 and g < 120 and b < 100

def measure_bar(path, title_rows, status_rows):
    width, height, pixels = read_ppm(path)
    top = min(title_rows + 2, height)
    bottom = min(title_rows + status_rows - 2, height)
    fill_hits = 0
    fill_total = 0
    text_hits = 0
    for y in range(top, bottom):
        row_fill = 0
        row_total = 0
        for x in range(width // 2, width):
            idx = (y * width + x) * 3
            if is_fill(pixels[idx], pixels[idx + 1], pixels[idx + 2]):
                row_fill += 1
            row_total += 1
        fill_hits += row_fill
        fill_total += row_total
        if row_total and row_fill / row_total >= 0.8:
            for x in range(width):
                idx = (y * width + x) * 3
                if is_ink(pixels[idx], pixels[idx + 1], pixels[idx + 2]):
                    text_hits += 1
    share = fill_hits / fill_total if fill_total else 0.0
    return share, text_hits

def count_content_below(path, content_top):
    width, height, pixels = read_ppm(path)
    if content_top >= height:
        return 0, width, height, pixels[0], pixels[1], pixels[2]
    bg_idx = (min(height - 1, content_top) * width + max(0, width - 8)) * 3
    br, bg, bb = pixels[bg_idx], pixels[bg_idx + 1], pixels[bg_idx + 2]
    diff = 0
    for y in range(content_top, height):
        for x in range(width):
            idx = (y * width + x) * 3
            if abs(pixels[idx] - br) + abs(pixels[idx + 1] - bg) + abs(pixels[idx + 2] - bb) > 60:
                diff += 1
    return diff, width, height, br, bg, bb

scale = read_scale(sys.argv[3])
title_rows = 36 * scale // 120
status_rows = 28 * scale // 120
content_top = title_rows + status_rows + 2
down_share, down_text = measure_bar(sys.argv[1], title_rows, status_rows)
up_share, up_text = measure_bar(sys.argv[2], title_rows, status_rows)
kept_pixels, down_width, down_height, bg_r, bg_g, bg_b = count_content_below(sys.argv[1], content_top)
print(f"disconnect: case (j) scale={scale}/120 title={title_rows} status={status_rows} down_fill={down_share:.3f} down_text={down_text} up_fill={up_share:.3f} up_text={up_text} kept_content={kept_pixels}")
print(f"disconnect: case (j) down below-bar region x=0..{down_width - 1} y={content_top}..{down_height - 1} background=({bg_r},{bg_g},{bg_b}) non_background_pixels={kept_pixels}")
if down_share < 0.8 or up_share > 0.05:
    sys.exit(1)
if down_text < 50 or down_text > 4000 or up_text != 0:
    sys.exit(1)
if kept_pixels < 20:
    sys.exit(1)
PY
  then
    dump_logs "$log" "$server2_log"
    exit 1
  fi
  start_v1_server hold "$sock" "$ready" "$accepted" "Ready" "$term_server_log"
  wait_for_file_logs "$ready" 200 "case (j) SIGTERM server ready" "$term_log" "$term_server_log"
  "$app_bin" --connect "unix:$sock" > /dev/null 2> "$term_log" &
  app_pid=$!
  track_pid "$app_pid"
  wait_for_file_logs "$accepted" 200 "case (j) SIGTERM server accept" "$term_log" "$term_server_log"
  started_ms="$(date +%s%3N)"
  kill -TERM "$app_pid"
  code=0
  wait_for_exit "$app_pid" "$stop_limit_ms" || code=$?
  finished_ms="$(date +%s%3N)"
  stop_server "$server_pid"
  elapsed_ms=$((finished_ms - started_ms))
  if [ "$code" -ne 0 ]; then
    echo "disconnect: case (j) SIGTERM expected exit code 0 within ${stop_limit_ms}ms, got $code after ${elapsed_ms}ms" >&2
    dump_logs "$term_log" "$term_server_log"
    exit 1
  fi
  echo "disconnect: case (j) disconnected bar shown while down, cleared after reconnect, SIGTERM exited 0 in ${elapsed_ms}ms"
}

run_case_j
