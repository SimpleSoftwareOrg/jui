#!/usr/bin/env bash
# platform/web/tests/run.sh: the web driver in headless Chrome on the SwiftShader adapter only (never the machine's GPU), against the stub core.
# Needs google-chrome (CHROME) and Node 20.10 or later. LVP_ICD (default lavapipe's icd file, when it exists) pins Vulkan to a CPU driver, so
# Chrome cannot reach a real GPU; the test also refuses any adapter that is not SwiftShader.
# CLANG (default: the pinned LLVM of the build, //tools/llvm:llvm; any clang with the wasm32 target and ld.lld beside it) builds the packages spike's
# toy for the package loader tests (packages/).
# scenario_live.mjs then plays every scenario under scenarios/ through the driver as a user meets it; the `notLive` headers name those the web
# does not play yet, by pass, with issue and reason, and each of them must still fail. They run twice: by mouse, then by touch on a mobile
# viewport (LIVE_TOUCH=1). WebGL2 plays a chosen set of them on a pull request and all of them in the nightly (LIVE_ALL=1).
# The real core's gallery and the same live scenarios run a second time with WebGPU turned off (JUI_WEBGL=1 for browser.mjs): the driver
# falls back to WebGL2 (js/gl.js, #73), on ANGLE's SwiftShader; digests must equal native and the last gallery frame the CPU golden.
# loading_test.mjs runs on both paths: the canvas is never black while the core loads, and the rounds of the network up to the first frame are counted (#668).
# image_fit_test.mjs measures a circle in a portrait and a landscape picture for every Image.fit, on WebGPU and WebGL2 (#1155).
# pictures_test.mjs: js/pictures.js comes with a page's first Image; held back, not there, and there again (#265).
# clock_test.mjs holds the clock of the tests (browser.mjs) to what its parts promise, on a page of its own.
# idle_test.mjs counts the drawn frames while the mouse moves inside one Button (none), enters the next (one) and the canvas resizes (#868).
# rest_test.mjs: a page that rests runs nothing, in every state a scenario does not have (hidden, with and without shared memory), and the judge calls six loops busy (#1089).
# bar_finger_test.mjs presses on the scrollbar with a finger and pulls at once, as an Android phone and as an iPhone: the page follows (#2213).
# busy_test.mjs taps while the page's main thread hangs for up to 1.5 s: each is a tap, and a press that stays is a long press (#1125).
# fling_test.mjs flings a long list of Button rows as an iPhone with the render worker started a second late and no runner clock: the glide
# starts at the release (frame times on the document's time base), and no frame has the picture of the frame before (#1090).
# sharp_scroll_test.mjs plays sharp flicks of an iPhone through the worker's host and the core, without a browser: what stands still, jumps or goes back.
# first_picture_test.mjs holds a package back: the first picture waits for it, 200 ms at most, and for one that is not there not at all (#1664).
# felt_test.mjs: with the option `felt` each answered press tells its times, in a worker and on the page; without it nothing is loaded (#1692).
# keyboard_test.mjs stops glides over text fields with a finger: no keyboard; a tap at rest or on a field that streaming pushes opens it (#1098).
# tile_test.mjs turns the wheel and swipes over a canvas inside a longer page: JUI takes what it can still move, the page has the rest (#1738).
# inside_test.mjs uses four pages (a List, a form, a page that fits, an open dialog) inside a longer page: what JUI has no use for is the page's (#265).
# mirror_keys_test.mjs presses keys while the browser's focus is on the accessibility mirror: they reach the core, and the focus follows (#1630).
# packages_asked_test.mjs opens pages with three of the packages work, code, track and mark: the fourth is not asked for (#1700).
# room_test.mjs sends a table that is too long for one message: the page keeps its rows and says so, the agent hears the limit (#1144, #1145).
# trouble_test.mjs does the same things on three hosts' pages with all well and in trouble (files refused, no frame, the device lost,
# late answers, the line cut): what arrives at the agent, what the fields hold and the last picture must be equal.
# busy_page_test.mjs flicks a List and holds a finger on it in a page slowed by 4: every flick glides, the held finger opens the menu (#1207).
# JUI_WEB_MINIFY=1 runs the JS as it ships (tools/web/minify.sh), otherwise the same files stay readable. JUI_WEB_CACHE is the scratch directory (default buck-out/jui-web, beside the build).
# LIVE_PART runs one part, so that CI runs the parts side by side (ci.yml, jobs web_tests and web); unset, every part runs:
#   mouse   the live scenarios by mouse on WebGPU, but for the touch pages ("pointer": "touch" or "device": "phone" in the header):
#           those are a touch run in every pass, so only the touch pass plays them
#   touch   the same by touch
#   webgl   the gallery and the chosen live scenarios on WebGL2; LIVE_ALL=1: all of them. Also rest_test.mjs, on WebGPU and on WebGL2
#   live    both, their scenarios dealt out together by length; what CI runs (mouse and touch are for a run by hand)
#   own     both again by the clock of the test (LIVE_CLOCK=test, live/own_time.mjs), dealt out as live; by mouse each file of the page comes
#           100 ms after it was asked for (LIVE_LATE=100). live/own_time.tsv names what fails or is late there.
#   core    the driver's tests on the core, the frame-time tests among them: they stay alone on their runner; and device_lost_test.mjs
#   page    the page as it comes: start files and line, loading, pictures and signs, a lost device and the packages
#   input   the page in use: keys and fingers, a canvas inside a longer page, resizing and rest, the fling test (page and input: about as long)
# LIVE_SHARD=K/N (a live part only) plays the Kth of N shares of about equal length of the list, and what the webgl part runs besides in K 1,
# but for the runs it gives the last shard.
# parts_test.sh holds the parts and their shards to the full list. JUI_WEB_LIST=1 builds nothing and prints the node commands the run would make.
# JUI_WEB_STAGE_ONLY=FILE stops after staging and writes the ring_check and scenario runner paths to FILE (webkit.sh). Exit 0: every check holds.
set -euo pipefail
parts="core page input live webgl own"
only="${LIVE_PART:-}"
[ -z "$only" ] || [[ " $parts mouse touch " == *" $only "* ]] || { echo "run.sh: LIVE_PART=$only is none of: $parts mouse touch" >&2; exit 2; }
part() { [ -z "$only" ] || [ "$only" = "$1" ] || { [ "$only" = live ] && [[ "$1" == mouse || "$1" == touch ]]; }; }
shard="${LIVE_SHARD:-1/1}"
[[ "$shard" =~ ^([1-9])/([1-9])$ ]] && [ "${BASH_REMATCH[1]}" -le "${BASH_REMATCH[2]}" ] || { echo "run.sh: LIVE_SHARD=$shard is not K/N" >&2; exit 2; }
shard_index="${BASH_REMATCH[1]}" shard_count="${BASH_REMATCH[2]}"
[ "$shard" = 1/1 ] || [[ " live mouse touch webgl own " == *" ${only:-none} "* ]] || { echo "run.sh: LIVE_SHARD needs LIVE_PART live, mouse, touch, webgl or own" >&2; exit 2; }
first_shard() { [ "$shard_index" = 1 ]; }
last_shard() { [ "$shard_index" = "$shard_count" ]; }
browsers="${LIVE_BROWSERS:-1}"
# unlisted LOG: names what took over 10 s and is not in live_seconds.tsv, by which the shards are dealt out.
unlisted() {
  awk 'NR == FNR { listed[$1] = 1; next }
    $1 == "time:" && $3 > 10 && !($2 in listed) {
      print "::notice title=live_seconds::" $2 " took " $3 " s and is not in platform/web/tests/live_seconds.tsv" }' "$here/live_seconds.tsv" "$1"
}
# live_pass PROFILE SCENARIO...: scenario_live.mjs over the scenarios in LIVE_BROWSERS players side by side, each in a browser of its
# own; each takes the next scenario nobody has taken (LIVE_QUEUE), so neither waits while the other has a slow half left. Their output
# follows one after the other. Red when one of them is, or a scenario was taken by none.
live_pass() {
  local profile="$1" all=("${@:2}") pids=() k code=0
  local queue="$cache/$1.queue" player=(node --experimental-websocket "$here/scenario_live.mjs" "$root" "$stage")
  local rest=("$icd" "$(awk '{ print $2 }' <<< "$runner")" "${all[@]}")
  if [ -n "$list" ]; then "${player[@]}" "$cache/$profile-0" "${rest[@]}"; return; fi
  rm -rf "$queue"
  mkdir -p "$queue"
  for ((k = 0; k < browsers; k++)); do
    LIVE_QUEUE="$queue" "${player[@]}" "$cache/$profile-$k" "${rest[@]}" > "$cache/$profile-$k.log" 2>&1 &
    pids[k]=$!
  done
  for k in "${!pids[@]}"; do
    wait "${pids[k]}" || code=1
    cat "$cache/$profile-$k.log"
    unlisted "$cache/$profile-$k.log"
  done
  [ "$(find "$queue" -mindepth 1 | wc -l)" = "${#all[@]}" ] || { echo "run.sh: a scenario of this pass was taken by no player" >&2; code=1; }
  return "$code"
}
list="${JUI_WEB_LIST:-}"
runner=""
if [ -n "$list" ]; then node() { echo "node LIVE_TOUCH=${LIVE_TOUCH:-} JUI_WEBGL=${JUI_WEBGL:-} LIVE_CORE=${LIVE_CORE:-}${LIVE_CLOCK:+ LIVE_CLOCK=$LIVE_CLOCK} $*"; }; fi
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_WEB_CACHE:-$root/buck-out/jui-web}"
buck2="${BUCK2:-gate/tools/buck2}"
icd="${LVP_ICD:-/usr/share/vulkan/icd.d/lvp_icd.json}"
[ -f "$icd" ] || icd=""
stage="$cache/stage"
cd "$root"
if [ -z "$list" ]; then
rm -rf "$stage" "$cache/failed" "$cache/flaky.tsv"
mkdir -p "$stage/js" "$cache/tmp"
export TMPDIR="$cache/tmp"
listing="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output //platform/web/stub:stub)"
cp "$(awk '{ print $2 }' <<< "$listing")" "$stage/stub.wasm"
probe="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output //tools/fonts:probe_wasm)"
mkdir -p "$stage/atlas"
cp "$(awk '{ print $2 }' <<< "$probe")" "$stage/probe.wasm"
cp render/shaders/quad.wgsl platform/web/gl/quad.glsl "$stage/"
cp platform/web/tests/atlas/atlas.html platform/web/tests/atlas/atlas.js "$stage/atlas/"
core="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output //catalogs/core:wasm //catalogs/core:recording)"
runner="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output \
  --target-platforms toolchains//:linux_release //tools/scenario:runner)"
ring_check="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output \
  --target-platforms toolchains//:linux_release //tools/scenario:ring_check)"
export RING_CHECK="$(awk '{ print $2 }' <<< "$ring_check")"
release="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output //catalogs:release)"
protocol="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output //platform/web/protocol:protocol)"
mkdir -p "$stage/core" "$stage/catalogs"
cp "$(awk '$1 == "jui//catalogs/core:wasm" { print $2 }' <<< "$core")" "$stage/jui.wasm"
cp "$(awk '$1 == "jui//catalogs/core:recording" { print $2 }' <<< "$core")" "$stage/jui.recording.wasm"
cp "$(awk '{ print $2 }' <<< "$protocol")" "$stage/protocol.wasm"
cp "$(awk '{ print $2 }' <<< "$release")"/* "$stage/catalogs/"
tools/packages/release_check.sh "$stage/catalogs"
cp platform/web/tests/core/core.html platform/web/tests/core/core.js "$stage/core/"
tools/fonts/web_fonts.sh "$stage/fonts"
cp platform/web/index.html platform/web/demo.js platform/web/scenario.html platform/web/scenario.js "$stage/"
cp platform/web/tests/scenarios/*.json "$stage/"
if [ "${JUI_WEB_MINIFY:-0}" = 1 ]; then tools/web/minify.sh platform/web/js "$stage/js"; tools/web/minify.sh platform/web/protocol "$stage/js"
else tools/web/minify.sh --readable platform/web/js "$stage/js"; tools/web/minify.sh --readable platform/web/protocol "$stage/js"; fi
tools/packages/release_check.sh "$stage/catalogs" "$stage/js"
if [ -z "${CLANG:-}" ]; then
  tree="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output //tools/llvm:llvm | awk '{ print $2 }')"
  CLANG="$tree/bin/clang-19"
fi
export CLANG
if [ -n "${CLANG:-}" ]; then
  "$here/packages/build.sh" "$cache/packages"
  mkdir -p "$stage/packages"
  cp "$cache/packages/site"/* "$here"/packages/worker.js "$here"/packages/probe.html "$stage/packages/"
fi
if [ -n "${JUI_WEB_STAGE_ONLY:-}" ]; then
  printf '%s\n' "$RING_CHECK" "$(awk '{ print $2 }' <<< "$runner")" > "$JUI_WEB_STAGE_ONLY"
  exit 0
fi
fi
if part core; then
node "$here/unit.mjs"
node "$here/live_unit.mjs" "$root"
node "$here/frame_lost_test.mjs"
node "$here/worker_gl_test.mjs"
node "$here/sharp_scroll_test.mjs" "$stage"
node "$here/pointer_box_test.mjs"
node "$here/passive_touch_test.mjs"
node "$here/a11y_chunk_test.mjs"
node "$here/a11y_late_test.mjs"
node "$here/drag_dom_test.mjs"
node --experimental-websocket "$here/launch_test.mjs" "$stage" "$cache/chrome-profile-launch" "$icd"
node --experimental-websocket "$here/clock_test.mjs" "$cache/chrome-profile-clock" "$icd"
node --experimental-websocket "$here/web_test.mjs" "$stage" "$cache/chrome-profile" "$icd"
node --experimental-websocket "$here/atlas/atlas_test.mjs" "$stage" "$cache/chrome-profile-atlas" "$icd"
for which in plain recording; do
LIVE_CORE=$which node --experimental-websocket "$here/core/core_test.mjs" "$root" "$stage" "$cache/chrome-profile-core" "$icd" "$(awk '{ print $2 }' <<< "$runner")" \
  "$root/scenarios/demo/gallery.jsonl"
done
node --experimental-websocket "$here/core/core_test.mjs" "$root" "$stage" "$cache/chrome-profile-core" "$icd" "$(awk '{ print $2 }' <<< "$runner")" \
  "$root/scenarios/demo/rows.jsonl"
node --experimental-websocket "$here/clipboard_test.mjs" "$stage" "$cache/chrome-profile-clipboard" "$icd"
node --experimental-websocket "$here/clipboard_selection_test.mjs" "$stage" "$cache/chrome-profile-clipboard-selection" "$icd"
node --experimental-websocket "$here/touch_field_test.mjs" "$stage" "$cache/chrome-profile-touch-field" "$icd"
node --experimental-websocket "$here/out_of_view_test.mjs" "$root" "$stage" "$cache/chrome-profile-out-of-view" "$icd"
node --experimental-websocket "$here/long_press_test.mjs" "$stage" "$cache/chrome-profile-long-press" "$icd"
node --experimental-websocket "$here/field_word_test.mjs" "$stage" "$cache/chrome-profile-field-word" "$icd"
node --experimental-websocket "$here/bar_finger_test.mjs" "$stage" "$cache/chrome-profile-bar-finger" "$icd"
node --experimental-websocket "$here/password_test.mjs" "$stage" "$cache/chrome-profile-password" "$icd"
node --experimental-websocket "$here/tab_password_test.mjs" "$stage" "$cache/chrome-profile-tab-password" "$icd"
node --experimental-websocket "$here/same_text_test.mjs" "$stage" "$cache/chrome-profile-same-text" "$icd"
node --experimental-websocket "$here/device_lost_test.mjs" "$root" "$stage" "$cache/chrome-profile-lost" "$icd"
fi
if part page; then
node --experimental-websocket "$here/start_files_test.mjs" "$stage" "$cache/chrome-profile-start-files" "$icd"
node --experimental-websocket "$here/regex_test.mjs" "$stage" "$cache/chrome-profile-regex" "$icd"
node --experimental-websocket "$here/packages_asked_test.mjs" "$stage" "$cache/chrome-profile-packages-asked" "$icd"
node --experimental-websocket "$here/start_line_test.mjs" "$stage" "$cache/chrome-profile-start-line" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/start_line_test.mjs" "$stage" "$cache/chrome-profile-start-line-gl" "$icd"
node --experimental-websocket "$here/loading_test.mjs" "$stage" "$cache/chrome-profile-loading" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/loading_test.mjs" "$stage" "$cache/chrome-profile-loading-gl" "$icd"
node --experimental-websocket "$here/image_fit_test.mjs" "$stage" "$cache/chrome-profile-fit" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/image_fit_test.mjs" "$stage" "$cache/chrome-profile-fit-gl" "$icd"
node --experimental-websocket "$here/pictures_test.mjs" "$stage" "$cache/chrome-profile-pictures" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/pictures_test.mjs" "$stage" "$cache/chrome-profile-pictures-gl" "$icd"
node --experimental-websocket "$here/signs_test.mjs" "$stage" "$cache/chrome-profile-signs" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/signs_test.mjs" "$stage" "$cache/chrome-profile-signs-gl" "$icd"
node --experimental-websocket "$here/early_stream_test.mjs" "$stage" "$cache/chrome-profile-early" "$icd"
node --experimental-websocket "$here/start_window_test.mjs" "$stage" "$cache/chrome-profile-window" "$icd"
node --experimental-websocket "$here/second_copy_test.mjs" "$stage" "$cache/chrome-profile-second" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/second_copy_test.mjs" "$stage" "$cache/chrome-profile-second-gl" "$icd"
node --experimental-websocket "$here/first_picture_test.mjs" "$stage" "$cache/chrome-profile-first" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/device_lost_test.mjs" "$root" "$stage" "$cache/chrome-profile-lost-gl" "$icd"
node --experimental-websocket "$here/scenario_run.mjs" "$stage" "$cache/chrome-profile-scenario" "$icd" ${SCENARIOS:-stub_click.json}
fi
if part input; then
node --experimental-websocket "$here/tile_test.mjs" "$stage" "$cache/chrome-profile-tile" "$icd"
node --experimental-websocket "$here/inside_test.mjs" "$stage" "$cache/chrome-profile-inside" "$icd"
node --experimental-websocket "$here/resize_test.mjs" "$stage" "$cache/chrome-profile-resize" "$icd"
node --experimental-websocket "$here/idle_test.mjs" "$root" "$stage" "$cache/chrome-profile-idle" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/idle_test.mjs" "$root" "$stage" "$cache/chrome-profile-idle-gl" "$icd"
node --experimental-websocket "$here/fling_test.mjs" "$root" "$stage" "$cache/chrome-profile-fling" "$icd"
node --experimental-websocket "$here/keyboard_test.mjs" "$root" "$stage" "$cache/chrome-profile-keyboard" "$icd"
node --experimental-websocket "$here/above_keyboard_test.mjs" "$stage" "$cache/chrome-profile-above-keyboard" "$icd"
node --experimental-websocket "$here/busy_test.mjs" "$root" "$stage" "$cache/chrome-profile-busy" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/busy_test.mjs" "$root" "$stage" "$cache/chrome-profile-busy-gl" "$icd"
node --experimental-websocket "$here/busy_page_test.mjs" "$root" "$stage" "$cache/chrome-profile-busy-page" "$icd"
node --experimental-websocket "$here/ui_thread_test.mjs" "$root" "$stage" "$cache/chrome-profile-ui-thread" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/ui_thread_test.mjs" "$root" "$stage" "$cache/chrome-profile-ui-thread-gl" "$icd"
node --experimental-websocket "$here/full_channel_test.mjs" "$stage" "$cache/chrome-profile-full-channel" "$icd"
node --experimental-websocket "$here/idle_action_test.mjs" "$stage" "$cache/chrome-profile-idle" "$icd"
node --experimental-websocket "$here/felt_test.mjs" "$stage" "$cache/chrome-profile-felt" "$icd"
JUI_WEBGL=1 node --experimental-websocket "$here/felt_test.mjs" "$stage" "$cache/chrome-profile-felt-gl" "$icd"
node --experimental-websocket "$here/mirror_keys_test.mjs" "$stage" "$cache/chrome-profile-mirror-keys" "$icd"
node --experimental-websocket "$here/room_test.mjs" "$stage" "$cache/chrome-profile-room" "$icd"
node --experimental-websocket "$here/replay_url_test.mjs" "$stage" "$cache/chrome-profile-replay-url" "$icd"
fi
# the shard's share of the lines of the standard input
# The shards are dealt out by length: the longest first, each to the shard with the least so far. live_seconds.tsv holds the scenarios of
# 4 s and more (the mean over the passes, from the `time:` lines of a CI run); every other one counts 2 s and a quarter of a second for each
# `pointer` line, so that a new page of long swipes is not dealt out as a short one (table_finger, 520 lines: 153 s). The order stays, the
# longest first: a long one taken last keeps one browser busy while the other has nothing left. FIXED: the load a shard has besides, "K:SECONDS ...".
in_shard() {
  awk -F '\t' -v top="$root/scenarios/" 'FILENAME == ARGV[1] { seconds[$1] = $2; next }
    FILENAME == ARGV[2] { cut = match($0, /:[0-9]+$/); name = substr($0, length(top) + 1, cut - length(top) - 1); sub(/\.jsonl$/, "", name)
      if (!(name in seconds)) seconds[name] = 2 + int(substr($0, cut + 1) / 4); next }
    { name = substr($1, length(top) + 1); sub(/[^\/]+\/\.\.\//, "", name); sub(/\.jsonl$/, "", name)
      print (name in seconds ? seconds[name] : 2) "\t" $0 }' "$here/live_seconds.tsv" <(grep -c '^{"pointer"' "${all[@]}") - \
    | LC_ALL=C sort -t "$(printf '\t')" -k1,1nr -k2,3 \
    | awk -F '\t' -v k="$shard_index" -v n="$shard_count" -v fixed="${FIXED:-}" 'BEGIN {
        for (i = split(fixed, given, " "); i > 0; i--) { split(given[i], one, ":"); load[one[1]] = one[2] } }
      {
        best = 1
        for (i = 2; i <= n; i++) if (load[i] + 0 < load[best] + 0) best = i
        load[best] += $1
        if (best == k) print $2 (NF > 2 ? "\t" $3 : "") }'
}
mapfile -t all < <(find "$root/scenarios" -name '*.jsonl' | LC_ALL=C sort)
# A pass's own pages. A touch page would be a touch run by mouse too, the same run as by touch; a page about the mouse says nothing
# about a finger.
# kinds: a line "KIND PATH" for each, KIND the header's own "pointer" (not one inside its "explore"), a phone's page a touch page.
kinds="$(command node -e 'const { readFileSync } = require("node:fs");
  for (const path of process.argv.slice(1)) {
    const line = readFileSync(path, "utf8").split("\n").find((text) => text.startsWith("{") && JSON.parse(text).scenario);
    const header = line ? JSON.parse(line).scenario : {};
    console.log(`${header.device === "phone" ? "touch" : header.pointer ?? "-"} ${path}`);
  }' "${all[@]}")"
mapfile -t mouse < <(sed -n '/^touch /!s/^[^ ]* //p' <<< "$kinds")
[ -z "${LIVE_ALL:-}" ] || [ "$only" != mouse ] || mouse=("${all[@]}")
mapfile -t touch < <(sed -n '/^mouse /!s/^[^ ]* //p' <<< "$kinds")
if [ "$only" = live ] || [ "$only" = own ]; then
  # the last shard of live runs trouble_test.mjs besides, which has the machine to itself for two minutes: it counts for two browsers
  besides=""
  [ "$only" = own ] || besides="$shard_count:240"
  mapfile -t dealt < <({ printf '%s\tmouse\n' "${mouse[@]}"; printf '%s\ttouch\n' "${touch[@]}"; } | FIXED="$besides" in_shard)
  mapfile -t mouse < <(printf '%s\n' "${dealt[@]}" | sed -n 's/\tmouse$//p')
  mapfile -t touch < <(printf '%s\n' "${dealt[@]}" | sed -n 's/\ttouch$//p')
else
  mapfile -t mouse < <(printf '%s\n' "${mouse[@]}" | in_shard)
  mapfile -t touch < <(printf '%s\n' "${touch[@]}" | in_shard)
fi
mapfile -t live < <(printf '%s\n' "${all[@]}" | in_shard)
# On a pull request WebGL2 plays a chosen set, these and the package scenarios; the nightly (LIVE_ALL=1) plays every scenario on it too.
gl=()
for name in a11y_activate a11y_focus a11y_long_press a11y_modal a11y_nested a11y_parts a11y_scroll a11y_set_value a11y_set_value_refused \
  a11y_step accessibility_attributes button agent_actions pointer_scale2 scroll_scale2 card checkbox choicepicker datetime hover_scroll icon \
  image keyboard_reach layout list list_scrolled_a11y modal nested_focus preferences scrollbar slider tabs tabs_scrolls text textedit \
  textedit_ime textedit_ime_outside textedit_pointer textedit_undo textfield textfield_ime_undo textfield_long textfield_multiline \
  textfield_state theme_family touch_field touch_keyboard ../demo/gallery ../demo/rows ../demo/till; do
  gl+=("$root/scenarios/basic/$name.jsonl")
done
# what the first and the last shard run besides, alone in one browser (70 s and 60 s), counts for two browsers
mapfile -t gl < <(printf '%s\n' "${gl[@]}" "$root"/scenarios/packages/*.jsonl | FIXED="1:140 $shard_count:120" in_shard)
[ -z "${LIVE_ALL:-}" ] || gl=("${live[@]}")
# The WebGPU passes play the core that records, so that every ring is judged; WebGL2 plays the one most pages load (live/core_file.mjs).
# The nightly plays every scenario on WebGPU with the plain one too (LIVE_PART=mouse LIVE_ALL=1 LIVE_CORE=plain).
if part mouse; then
LIVE_CORE="${LIVE_CORE:-recording}" live_pass chrome-profile-live "${mouse[@]}"
fi
if part touch; then
LIVE_CORE="${LIVE_CORE:-recording}" LIVE_TOUCH=1 live_pass chrome-profile-live "${touch[@]}"
# after the pages, not beside them: its three browsers and theirs would starve each other
if last_shard; then
LIVE_CORE=plain node --experimental-websocket "$here/trouble_test.mjs" "$root" "$stage" "$cache/chrome-profile-trouble" "$icd"
fi
fi
if part own; then
LIVE_CORE=recording LIVE_RETRY=0 LIVE_CLOCK=test LIVE_LATE=100 live_pass chrome-profile-live-own "${mouse[@]}"
LIVE_CORE=recording LIVE_RETRY=0 LIVE_CLOCK=test LIVE_TOUCH=1 live_pass chrome-profile-live-own "${touch[@]}"
fi
if part webgl; then
if first_shard; then
for which in plain recording; do
LIVE_CORE=$which JUI_WEBGL=1 node --experimental-websocket "$here/core/core_test.mjs" "$root" "$stage" "$cache/chrome-profile-core-gl" "$icd" "$(awk '{ print $2 }' <<< "$runner")" \
  "$root/scenarios/demo/gallery.jsonl"
done
fi
LIVE_CORE=plain JUI_WEBGL=1 live_pass chrome-profile-live-gl "${gl[@]}"
# rest_test.mjs, one renderer in each shard: in the base part its two runs made the longest job longer.
if first_shard; then
JUI_WEBGL=1 node --experimental-websocket "$here/tab_password_test.mjs" "$stage" "$cache/chrome-profile-tab-password-gl" "$icd"
node --experimental-websocket "$here/rest_test.mjs" "$root" "$stage" "$cache/chrome-profile-rest" "$icd"
fi
if last_shard; then
JUI_WEBGL=1 node --experimental-websocket "$here/rest_test.mjs" "$root" "$stage" "$cache/chrome-profile-rest-gl" "$icd"
fi
if first_shard; then
LIVE_CORE=plain JUI_WEBGL=1 LIVE_TOUCH=1 live_pass chrome-profile-live-gl \
  "$root"/scenarios/basic/{button,list,textfield,textedit,touch_keyboard}.jsonl
fi
# The renderer on the page, as where a browser cannot draw in a worker (Safari without WebGPU): a held clock, a press and typing, so
# that a fault of that path alone is seen on a pull request and not only in the nightly's WebKit; the player lags a second (LIVE_LAG).
if last_shard; then
LIVE_CORE=plain LIVE_RENDER_MAIN=1 LIVE_LAG=1000 LIVE_TOUCH=1 live_pass chrome-profile-live-page "$root"/scenarios/{basic/tabs,basic/textfield,demo/till}.jsonl
fi
fi
if part page && { [ -n "${CLANG:-}" ] || [ -n "$list" ]; }; then node --experimental-websocket "$here/packages_test.mjs" "$stage" "$cache/chrome-profile-packages" "$icd"; fi
