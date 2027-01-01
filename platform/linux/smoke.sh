#!/usr/bin/env bash
# platform/linux/smoke.sh: the demo agent's gallery (#125) in jui-linux (build.sh) on Weston's X11 backend in Xvfb (the headless
# backend has no seat, so no clipboard), once through Vulkan on lavapipe under the validation layer and once through the CPU
# rasteriser. Each run follows platform/linux/gallery.script: it waits for the gallery, taps the Primary button (the action goes to the
# agent through platform/linux/transport and the protocol, and the agent's answer is applied and drawn), types Cyrillic into a text
# field and checks its value, cuts it to the Wayland clipboard and pastes it back twice, moves the focus, maximizes the window (the Vulkan
# renderer resizes its target and keeps its device and glyph atlas), waits until nothing moves any more and saves the frame. Weston runs without its panel, so a maximized window
# is the whole output in both runs, whenever the panel would have come up.
# At the end of each run the window uploads its replay ring to the agent (#26), which keeps it with the session's messages; jui-linux
# jui-replay then replays the ring into a fresh core and must reach every recorded frame digest.
# Exit 0: both runs finished the script, zero validation messages, the agent received both actions, the two frames agree (no channel
# more than eight 8-bit steps apart and fewer than 0.1% more than two apart), both runs ended on the same display-list digest and both
# replays reproduced every digest, each run cut once and pasted twice, and a frame went to Vulkan in more than one part (the driver
# draws 256 instances at a time).
# JUI_NATIVE_TIMING=OUT.json also scrolls the demo agent's 100,000 rows by the wheel on Vulkan (lavapipe) and writes the frame time (the
# driver's frame and its draw, median and max over the run) as a record fragment, target native_frame (tools/budget/record.sh).
# JUI_ATSPI_CHECK=1 also runs the gallery under a private session bus (dbus-run-session) and reads and clicks it over AT-SPI
# (platform/linux/atspi/tests/live.sh with busctl and jq; at-spi2-core for the bus), then sets a
# text field over AT-SPI and checks the value the Save button's action sends (live.sh value), and presses a button under an open dialog (live.sh covered).
# Needs weston (WESTON overrides), Xvfb (XVFB overrides), node and JUI_RENDER_CACHE; JUI_AGENT_PORT picks the agent's port (default 8147).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
out="$cache/linux"
runtime="$out/runtime"
port="${JUI_AGENT_PORT:-8147}"
replays="$out/replays"
mkdir -p "$runtime" "$replays" && chmod 700 "$runtime" && rm -f "$runtime/jui-smoke" "$runtime/jui-smoke.lock" "$out/xvfb.display"
export XDG_RUNTIME_DIR="$runtime"
node "$root/demo/agent/server.mjs" --port "$port" --replays "$replays" > "$out/agent.log" 2>&1 &
agent=$!
xserver=""
trap 'kill "$agent" "$xserver" 2> /dev/null || true' EXIT
# shellcheck source=platform/linux/xvfb.sh
. "$here/xvfb.sh"
start_xvfb "$out" smoke || exit 1
printf '[shell]\npanel-position=none\n' > "$out/weston.ini"
DISPLAY=":$(cat "$out/xvfb.display")" "${WESTON:-weston}" --backend=x11 --use-pixman --socket=jui-smoke --width=1024 --height=768 \
  --config="$out/weston.ini" --idle-time=0 > "$out/weston.log" 2>&1 &
compositor=$!
trap 'kill "$compositor" "$agent" "$xserver" 2> /dev/null || true' EXIT
for _ in $(seq 200); do [ -S "$runtime/jui-smoke" ] && grep -q "demo agent on" "$out/agent.log" && break; sleep 0.1; done
[ -S "$runtime/jui-smoke" ] || { echo "smoke: weston did not start" >&2; cat "$out/weston.log" >&2; exit 1; }
grep -q "demo agent on" "$out/agent.log" || { echo "smoke: the demo agent did not start" >&2; cat "$out/agent.log" >&2; exit 1; }
export WAYLAND_DISPLAY=jui-smoke
replay() { # replay MODE: the ring the MODE run uploaded, replayed against the session's messages
  "$out/jui-replay" --replay "$replays/gallery-1.log" --session "$replays/gallery-1.jsonl" 2> "$out/$1-replay.log" \
    || { cat "$out/$1-replay.log" >&2; echo "smoke: the $1 run's replay diverged" >&2; exit 1; }
  grep -E "^jui: replay" "$out/$1-replay.log"
}
gallery() { # gallery MODE: one scripted run, its stderr in MODE.log
  rm -f "$replays"/gallery-*
  timeout 180 "$out/jui-linux" --agent "http://127.0.0.1:$port/gallery.jsonl" --actions "http://127.0.0.1:$port/gallery/actions" \
    --replay-upload "http://127.0.0.1:$port/gallery/replay" --script "$here/gallery.script" --shot "$out/$1.ppm" 2> "$out/$1.log" || { cat "$out/$1.log" >&2; echo "smoke: the $1 run failed" >&2; exit 1; }
  grep -E "^jui: (Vulkan|agent|[0-9]+ frames|replay ring|clipboard)" "$out/$1.log"
  grep -q "^jui: clipboard copies 1, pastes 2" "$out/$1.log" || { echo "smoke: the $1 run did not cut once and paste twice" >&2; exit 1; }
  replay "$1"
}
timing() { # the rows screen (100,000 rows) scrolled by the wheel on Vulkan: the frame time fragment for tools/budget/record.sh
  { echo "wait Row 1"; for _ in $(seq 200); do echo "wheel 5"; echo "drawn"; done; } > "$out/rows.script"
  timeout 180 "$out/jui-linux" --agent "http://127.0.0.1:$port/rows.jsonl" --actions "http://127.0.0.1:$port/rows/actions" --replay-upload none \
    --script "$out/rows.script" --timing "$out/rows-timing.json" 2> "$out/rows.log" || { cat "$out/rows.log" >&2; echo "smoke: the rows run failed" >&2; exit 1; }
  grep -E "^jui: (Vulkan|[0-9]+ frames|frame time)" "$out/rows.log"
  jq -c '. + {scenario: "rows"}' "$out/rows-timing.json" > "$JUI_NATIVE_TIMING"
}
atspi_check() { # the gallery under a private session bus with the AT-SPI bus, read and clicked as a screen reader does (atspi/tests/live.sh tree)
  local before after
  before="$(grep -c '"sourceComponentId":"button_primary"' "$out/agent.log" || true)"
  dbus-run-session -- bash -c '"$1" --agent "$2" --actions "$3" --replay-upload none --frames 1000000 2> "$4" & app=$!
    "$5" "$6" "$7"; code=$?; kill "$app"; wait "$app" 2> /dev/null; exit "$code"' atspi "$out/jui-linux" \
    "http://127.0.0.1:$port/gallery.jsonl" "http://127.0.0.1:$port/gallery/actions" "$out/atspi.log" "$here/atspi/tests/live.sh" tree "$out/agent.log" \
    || { cat "$out/atspi.log" >&2; echo "smoke: the AT-SPI check failed" >&2; exit 1; }
  after="$(grep -c '"sourceComponentId":"button_primary"' "$out/agent.log" || true)"
  [ "$after" -gt "$before" ] || { echo "smoke: the AT-SPI click did not reach the agent" >&2; exit 1; }
  echo "smoke: the AT-SPI click reached the agent"
}
atspi_value_check() { # the edit screen under a private session bus: set a text field over AT-SPI, click Save, check the action's value
  local before after
  before="$(grep -F -c '"name":"Bus value"' "$out/agent.log" || true)"
  dbus-run-session -- bash -c '"$1" --agent "$2" --actions "$3" --replay-upload none --frames 1000000 2> "$4" & app=$!
    "$5" "$6" "$7"; code=$?; kill "$app"; wait "$app" 2> /dev/null; exit "$code"' atspi "$out/jui-linux" \
    "http://127.0.0.1:$port/gallery_edit.jsonl" "http://127.0.0.1:$port/gallery_edit/actions" "$out/atspi-value.log" \
    "$here/atspi/tests/live.sh" value "$out/agent.log" \
    || { cat "$out/atspi-value.log" >&2; echo "smoke: the AT-SPI set value check failed" >&2; exit 1; }
  after="$(grep -F -c '"name":"Bus value"' "$out/agent.log" || true)"
  [ "$after" -gt "$before" ] || { echo "smoke: the AT-SPI set value did not reach the agent" >&2; exit 1; }
  echo "smoke: the AT-SPI set value reached the agent"
}
atspi_covered_check() { # the overlay screen: a button under an open dialog is not pressed over AT-SPI, and is once the dialog is closed
  dbus-run-session -- bash -c '"$1" --agent "$2" --actions "$3" --replay-upload none --frames 1000000 2> "$4" & app=$!
    "$5" "$6" "$7"; code=$?; kill "$app"; wait "$app" 2> /dev/null; exit "$code"' atspi "$out/jui-linux" \
    "http://127.0.0.1:$port/gallery_overlay.jsonl" "http://127.0.0.1:$port/gallery_overlay/actions" "$out/atspi-covered.log" \
    "$here/atspi/tests/live.sh" covered "$out/agent.log" \
    || { cat "$out/atspi-covered.log" >&2; echo "smoke: the AT-SPI covered button check failed" >&2; exit 1; }
}
pictures() { # the two saved frames against each other, and where they differ
  local one="$out/vulkan.ppm" two="$out/cpu.ppm" head
  head="$(head -n 1 "$one")"
  [ "$head" = "$(head -n 1 "$two")" ] && [ "$(stat -c %s "$one")" = "$(stat -c %s "$two")" ] || { echo "smoke: sizes differ: $head, $(head -n 1 "$two")"; return 1; }
  { cmp -l "$one" "$two" || true; } | awk -v head="$head" -v bytes="$(stat -c %s "$one")" '
    function number(octal) { return int(octal / 100) * 64 + int(octal % 100 / 10) * 8 + octal % 10 }
    BEGIN { split(head, size, " "); width = size[2]; first = length(head) + 1; left = top = 1e9 }
    { apart = number($2) - number($3); if (apart < 0) apart = -apart; if (apart > largest) largest = apart }
    apart > 2 {
      count++; point = int(($1 - 1 - first) / 3); column = point % width; row = int(point / width)
      if (column < left) left = column; if (column > right) right = column; if (row < top) top = row; if (row > bottom) bottom = row
    }
    END {
      share = count / (bytes - first)
      printf "smoke: %s Vulkan against CPU, largest difference %d, %.5f%% of channels more than 2 apart\n", head, largest, share * 100
      if (count) printf "smoke: the pictures differ from %d,%d to %d,%d\n", left, top, right, bottom
      exit !(largest <= 8 && share < 0.001)
    }'
}
JUI_VALIDATE=1 gallery vulkan
JUI_RASTER=cpu gallery cpu
[ -z "${JUI_NATIVE_TIMING:-}" ] || timing
grep -q "Vulkan on" "$out/vulkan.log" || { echo "smoke: the Vulkan run fell back to the CPU rasteriser" >&2; exit 1; }
grep -qE "frame parts up to ([2-9]|[1-9][0-9])$" "$out/vulkan.log" || { echo "smoke: the gallery did not draw a frame in more than one part" >&2; exit 1; }
grep -qE "renderer starts 1, resizes [1-9]" "$out/vulkan.log" || { echo "smoke: the maximized window did not keep its Vulkan renderer" >&2; exit 1; }
digest() { sed -n 's/.*digest \([0-9a-f]*\).*/\1/p' "$out/$1.log"; }
[ "$(digest vulkan)" = "$(digest cpu)" ] || { echo "smoke: the runs ended on different digests: $(digest vulkan) $(digest cpu)" >&2; pictures >&2 || true; exit 1; }
actions="$(grep -c '"sourceComponentId":"button_primary"' "$out/agent.log" || true)"
[ "$actions" = 2 ] || { echo "smoke: the agent received $actions Primary actions, not 2" >&2; cat "$out/agent.log" >&2; exit 1; }
pictures
"$here/skeleton.sh" "$out"
[ -z "${JUI_ATSPI_CHECK:-}" ] || { atspi_check; atspi_value_check; atspi_covered_check; }
bash "$here/disconnect.sh"
