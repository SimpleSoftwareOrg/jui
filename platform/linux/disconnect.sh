#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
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
  node "$here/agent_stub.mjs" socket "$sock" "$mode" "$ready_file" "$accept_file" > /dev/null &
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
  node "$here/agent_stub.mjs" http "$port_file" "$mode" "$accept_file" "$replay_file" > /dev/null &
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
  local server_pid app_pid port started_ms finished_ms elapsed_ms code=0
  start_http_server hold "$port_file" "$accepted" "$replay_seen"
  wait_for_file "$port_file" "case (k) SIG$signal HTTP server ready"
  port="$(cat "$port_file")"
  env --default-signal=INT,HUP,PIPE "$app_bin" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" --replay-upload "http://127.0.0.1:$port/gallery/replay" > /dev/null 2> "$log" &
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

bar_of() { # bar_of PICTURE TITLE_ROWS STATUS_ROWS: how much of the status bar's right half has its colour, dark points in it, and points below it that are not background
  local head
  head="$(head -n 1 "$1")" # P6 WIDTH HEIGHT 255
  od -An -v -tu1 -j $((${#head} + 1)) "$1" | awk -v width="$(cut -d' ' -f2 <<< "$head")" -v title="$2" -v status="$3" '
    function near(value, wanted) { return value >= wanted - 6 && value <= wanted + 6 }
    function apart(one, two) { return one > two ? one - two : two - one }
    function point() {
      if (row >= title + 2 && row < title + status - 2) {
        dark += red < 120 && green < 120 && blue < 100
        if (column >= half) filled += near(red, 255) && near(green, 241) && near(blue, 184)
      }
      if (row >= below) reds[row, column] = red " " green " " blue
    }
    function line_ends() {
      if (row >= title + 2 && row < title + status - 2) { all += width - half; hits += filled; if (filled >= 0.8 * (width - half)) inked += dark }
      if (row == below) split(reds[row, width - 8], ground, " ")
      if (row >= below) for (at = 0; at < width; at++) { split(reds[row, at], one, " "); delete reds[row, at]; kept += apart(one[1], ground[1]) + apart(one[2], ground[2]) + apart(one[3], ground[3]) > 60 }
      dark = filled = column = 0; row++
    }
    BEGIN { half = int(width / 2); below = title + status + 2; row = column = 0 }
    { for (field = 1; field <= NF; field++) {
        if (channel == 0) red = $field; else if (channel == 1) green = $field; else { blue = $field; point(); if (++column == width) line_ends() }
        channel = (channel + 1) % 3
    } }
    END { printf "%.3f %d %d\n", all ? hits / all : 0, inked, kept }'
}

bar_pictures() { # bar_pictures DOWN UP LOG: the bar with its text and the kept screen below it while the agent is away, and no bar afterwards
  local scale title status down_share down_text kept up_share up_text
  scale="$(sed -n 's/.*at \([0-9][0-9]*\)\/120,.*/\1/p' "$3" | head -n 1)"
  [ -n "$scale" ] || { echo "disconnect: case (j) missing scale in app log" >&2; return 1; }
  title=$((36 * scale / 120)) status=$((28 * scale / 120))
  read -r down_share down_text kept < <(bar_of "$1" "$title" "$status")
  read -r up_share up_text _ < <(bar_of "$2" "$title" "$status")
  echo "disconnect: case (j) scale=$scale/120 title=$title status=$status down_fill=$down_share down_text=$down_text up_fill=$up_share up_text=$up_text kept_content=$kept"
  awk -v down="$down_share" -v up="$up_share" 'BEGIN { exit !(down >= 0.8 && up <= 0.05) }' && [ "$down_text" -ge 50 ] && [ "$down_text" -le 4000 ] && [ "$up_text" = 0 ] && [ "$kept" -ge 20 ]
}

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
    node "$here/agent_stub.mjs" socket "$path" "$mode" "$ready_file" "$accept_file" "$text" "$extra_lines" > "$srv_log" 2>&1 &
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
  if ! bar_pictures "$down_shot" "$up_shot" "$log"; then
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
