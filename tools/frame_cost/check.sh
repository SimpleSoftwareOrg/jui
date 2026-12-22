#!/usr/bin/env bash
set -euo pipefail

probe_field() {
  tr ' ' '\n' <<< "$1" | awk -F= -v key="$2" '$1 == key { print $2; exit }'
}

expect_abort() {
  local label="$1"
  shift
  set +e
  probe_output="$("$@" 2>&1)"
  probe_status=$?
  set -e
  if [ "$probe_status" = 0 ] || ! grep -q '^frame_cost: aborted ' <<< "$probe_output"; then
    echo "check: $label abort failed status=$probe_status output=$probe_output" >&2
    exit 1
  fi
}

  caps=(-DJUI_FRAME_COST=1 -DJUI_FRAME_NODE_CAP=16384 -DJUI_DRAW_CAP=65536 -DJUI_TARGET_CAP=16384
        -DJUI_FRAME_TEXT_BYTES=2097152 -DJUI_ROW_CAP=16384 -DJUI_ROW_ARENA_CAPACITY=262144)
  refusal_caps=(-DJUI_FRAME_COST=1 -DJUI_FRAME_NODE_CAP=16384 -DJUI_DRAW_CAP=65536 -DJUI_TARGET_CAP=1024
        -DJUI_FRAME_TEXT_BYTES=2097152 -DJUI_ROW_CAP=16384 -DJUI_ROW_ARENA_CAPACITY=262144)
  build_binary check "${caps[@]}" > /dev/null
  build_binary check_refusal "${refusal_caps[@]}" > /dev/null
  bin="$work/check/frame_cost"
  refusal_bin="$work/check_refusal/frame_cost"
  printf '#include "core/frame/frame.h"\n' > "$work/cap_override.c"
  if "$clang" "${target_cflags[@]}" "${cflags[@]}" -DJUI_FRAME_NODE_CAP=1024 -fsyntax-only "$work/cap_override.c" 2> "$work/cap_override.err"; then
    echo "check: cap override without JUI_FRAME_COST compiled" >&2
    exit 1
  fi
  if ! grep -q "JUI_FRAME_COST_REQUIRED_FOR_CAP_OVERRIDES" "$work/cap_override.err"; then
    echo "check: cap override failed without the cap override diagnostic" >&2
    cat "$work/cap_override.err" >&2
    exit 1
  fi
  printf '#include "core/tables/tables.h"\n' > "$work/row_cap_override.c"
  if "$clang" "${target_cflags[@]}" "${cflags[@]}" -DJUI_ROW_CAP=1024 -fsyntax-only "$work/row_cap_override.c" 2> "$work/row_cap_override.err"; then
    echo "check: row cap override without JUI_FRAME_COST compiled" >&2
    exit 1
  fi
  if ! grep -q "JUI_FRAME_COST_REQUIRED_FOR_ROW_CAPS" "$work/row_cap_override.err"; then
    echo "check: row cap override failed without the row cap override diagnostic" >&2
    cat "$work/row_cap_override.err" >&2
    exit 1
  fi
  echo "check: static cap guards ok (frame and row cap overrides with the measurement flag off refused)"
  line="$("$bin" 512 2)"
  nodes="$(field "$line" nodes)"
  draws="$(field "$line" draws)"
  targets="$(field "$line" targets)"
  refused="$(field "$line" refused)"
  overflows="$(field "$line" overflows)"
  coordinates="$(field "$line" coordinates)"
  clock_failures="$(field "$line" clock_failures)"
  rebuilds_med="$(field "$line" rebuilds_med)"
  rebuilds_max="$(field "$line" rebuilds_max)"
  if [ "$nodes" != "512" ] || [ "$draws" != "418" ] || [ "$targets" != "70" ] ||
     [ "$refused" != "0" ] || [ "$overflows" != "0" ] || [ "$coordinates" != "0" ] ||
     [ "$clock_failures" != "0" ] || [ "$rebuilds_med" != "1" ] || [ "$rebuilds_max" != "1" ]; then
    echo "check: pinned 512 counts mismatch $line" >&2
    exit 1
  fi
  echo "check: pinned 512 counts ok nodes=$nodes draws=$draws targets=$targets rebuilds=$rebuilds_med/$rebuilds_max"
  expect_abort refusal "$refusal_bin" 8192 1
  refused="$(probe_field "$probe_output" refused)"
  overflows="$(probe_field "$probe_output" overflows)"
  coordinates="$(probe_field "$probe_output" coordinates)"
  clock_failures="$(probe_field "$probe_output" clock_failures)"
  if ! [[ "$refused" =~ ^[1-9][0-9]*$ ]] || [ "$overflows" != "0" ] ||
     [ "$coordinates" != "0" ] || [ "$clock_failures" != "0" ]; then
    echo "check: refusal abort counters wrong $probe_output" >&2
    exit 1
  fi
  echo "check: refusal abort ok $probe_output"
  expect_abort overflow "$bin" 16384 1
  refused="$(probe_field "$probe_output" refused)"
  overflows="$(probe_field "$probe_output" overflows)"
  coordinates="$(probe_field "$probe_output" coordinates)"
  clock_failures="$(probe_field "$probe_output" clock_failures)"
  if [ "$refused" != "0" ] || ! [[ "$overflows" =~ ^[1-9][0-9]*$ ]] ||
     [ "$coordinates" != "0" ] || [ "$clock_failures" != "0" ]; then
    echo "check: overflow abort counters wrong $probe_output" >&2
    exit 1
  fi
  echo "check: overflow abort ok $probe_output"
  expect_abort coordinate "$bin" --tall
  refused="$(probe_field "$probe_output" refused)"
  overflows="$(probe_field "$probe_output" overflows)"
  coordinates="$(probe_field "$probe_output" coordinates)"
  clock_failures="$(probe_field "$probe_output" clock_failures)"
  if [ "$refused" != "0" ] || [ "$overflows" != "0" ] ||
     ! [[ "$coordinates" =~ ^[1-9][0-9]*$ ]] || [ "$clock_failures" != "0" ]; then
    echo "check: coordinate abort counters wrong $probe_output" >&2
    exit 1
  fi
  echo "check: coordinate abort ok $probe_output"
  echo "check: ok"
  exit 0
