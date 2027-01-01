#!/usr/bin/env bash
# platform/android/tests/cycles.sh APK CYCLES OUT: installs APK on the device adb talks to (an emulator or a phone; ANDROID_SERIAL picks
# one), launches it, and runs CYCLES rounds of: leave to the home screen and come back (pause, stop, window lost; start, resume, window
# made), then rotate the display (window resized, the surface re-created at the new size). Each step waits for the app's own log: the surface
# is released, or a new one is attached and a frame was drawn on it. After three warm-up rounds and after the last
# round it records the process's PSS (dumpsys meminfo), RSS, open descriptors and threads (/proc, needs `adb root`, as on emulator images), then
# ends the activity with a change to night and reads the render thread's own count of attaches, releases and refused events from logcat.
# No agent is there to be reached (debug.jui.server).
# Writes OUT (one JSON object) and OUT.log (the app's log lines until its render thread ends). Exit 0 when every round was seen, the lifecycle
# stayed balanced, nothing was refused, the frames never failed and descriptors and threads did not grow; otherwise a FAIL line says what does not hold.
set -euo pipefail
apk="$1" cycles="$2" out="$3"
package=dev.jui.gallery
activity="$package/android.app.NativeActivity"
work="$(mktemp -d)"
trap 'adb shell "cmd uimode night no; wm user-rotation lock 0; setprop debug.jui.count 0; setprop debug.jui.server \"\"" > /dev/null 2>&1 || true; rm -rf "$work"' EXIT

exec {errors}>&2 # also for what runs with its own words thrown away
adb() { # every call of adb ends, with its answer or after two minutes with a line
  local code=0
  timeout --foreground 120 adb "$@" < /dev/null || code=$?
  [ "$code" != 124 ] || echo "FAIL android cycles: no answer in 120 s from adb $*" | tee -a "$work/hung" >&"$errors"
  return "$code"
}

within() { # within SECONDS COMMAND...: asks until COMMAND holds, for so many seconds in all
  timeout "$1" bash -c 'until "$@"; do :; done' within "${@:2}"
}

app_log() { adb logcat -d -s jui:I "$package:I"; } # the app's own lines, and those of its Java runtime
count() { app_log | awk -v words="$1" 'index($0, words) { number++ } END { print number + 0 }'; }
logged() { [ "$(count "$2")" -ge "$1" ]; } # logged NUMBER WORDS
shown() { # shown NUMBER: so many surfaces were attached, and a frame was drawn on the last one
  app_log | awk -v number="$1" '/surface attached/ { seen++; before = frames } /asleep after turns and frames/ { frames = $NF }
    END { exit !(seen >= number && frames > before) }'
}
# The home screen can turn the display once more, as the last app before left it, so this asks for upright each time, with the app in front.
upright() {
  adb shell wm user-rotation lock 0
  shown 1 && app_log | awk '/surface attached/ { high = $NF > $(NF - 1) } END { exit !high }' && adb shell dumpsys window displays | awk '/mCurrentRotation=/ && !seen++ { zero = /=ROTATION_0/ } END { exit !zero }'
}
export work errors package
export -f adb app_log count logged shown upright # for `within`

missing() {
  app_log | tail -n 40 || true
  echo "FAIL android cycles: $1"
  exit 1
}

after() { # after WORDS WHAT TEST COMMAND...: COMMAND brings one more line with WORDS, and TEST holds of that number within 10 s
  local number
  number=$(($(count "$1") + 1))
  adb shell "${@:4}" > /dev/null
  within 10 "$3" "$number" "$1" || missing "$2"
}

pss_of() { adb shell dumpsys meminfo "$package" | awk '/TOTAL PSS:/ { pss = $3 } /^ *TOTAL / && !pss { pss = $2 } END { print pss }' | tr -d '\r'; }
rss_of() { adb shell "grep VmRSS /proc/$1/status" | awk '{ print $2 }' | tr -d '\r'; }
# The descriptors, those of the graphics driver (it opens and closes some by itself) apart; and the threads that are not Android's own pool.
fds_of() { adb shell "ls -l /proc/$1/fd" | awk '$NF ~ /^(\/dev\/goldfish|anon_inode:sync_file)/ { driver++; next } / -> / { own++ } END { print own + 0, driver + 0 }'; }
threads_of() { adb shell "cat /proc/$1/task/*/comm" | grep -cvE '^(binder:|Runtime worker)'; }
# no_more PID FDS THREADS: the app holds no more than these, and $work/held what it holds. Java objects that nobody uses any more hold
# descriptors until they are collected, one more after each turn of the display, so a collection comes first.
no_more() {
  local collected own driver threads
  collected=$(($(count 'Explicit concurrent') + 1))
  adb shell kill -USR1 "$1"
  until logged "$collected" 'Explicit concurrent'; do :; done
  read -r own driver < <(fds_of "$1")
  threads="$(threads_of "$1")"
  printf '"fds": %s, "driver_fds": %s, "threads": %s' "$own" "$driver" "$threads" > "$work/held"
  [ "$own" -le "$2" ] && [ "$threads" -le "$3" ]
}
export -f fds_of threads_of no_more
probe() { # probe FDS THREADS: what the app holds, no more than these or what it still holds after 10 s
  local pid
  pid="$(adb shell pidof "$package" | tr -d '\r')"
  rm -f "$work/held"
  after 'agent session failed' 'the app does not try to reach its agent again' logged true >&2 # a try holds a descriptor
  within 10 no_more "$pid" "$1" "$2" || [ -s "$work/held" ] || missing 'the Java runtime does not collect' >&2
  printf '{"pss_kib": %s, "rss_kib": %s, %s}' "$(pss_of)" "$(rss_of "$pid")" "$(< "$work/held")"
}

adb wait-for-device
adb root > /dev/null 2>&1 || true
adb wait-for-device
adb uninstall "$package" > /dev/null 2>&1 || true
adb install -r "$apk" > /dev/null
adb shell cmd uimode night no > /dev/null
adb shell setprop debug.jui.server 10.0.2.2:9
adb shell setprop debug.jui.count 1
adb shell input keyevent KEYCODE_WAKEUP
adb logcat -G 16M > /dev/null 2>&1 || true
adb logcat -c
after 'surface attached' 'the app draws nothing' shown am start -W -n "$activity"
within 10 upright || missing 'the display does not turn upright'
round() {
  after 'surface released' "round $1: the surface is not released behind the home screen" logged input keyevent KEYCODE_HOME
  after 'surface attached' "round $1: nothing is drawn on a new surface when the app is back" shown am start -W -n "$activity"
  after 'surface attached' "round $1: nothing is drawn on a new surface when the display has turned" shown wm user-rotation lock $(($1 % 2))
}
warmup=3
for ((number = 1; number <= warmup; number++)); do round "$number"; done
before="$(probe 1000 1000)"
for ((number = warmup + 1; number <= warmup + cycles; number++)); do round "$number"; done
[ $(((warmup + cycles) % 2)) = 0 ] || after 'surface attached' 'nothing is drawn on a new surface when the display is upright again' shown wm user-rotation lock 0
last="$(probe "$(jq .fds <<< "$before")" "$(jq .threads <<< "$before")")"
after 'lifecycle balanced, refused' 'the render thread does not end with the activity' logged cmd uimode night yes
app_log | sed '/lifecycle balanced, refused/q' > "$out.log"
numbers_of() { awk -v words="$1" 'index($0, words) { numbers = $(NF - 1) " " $NF } END { print numbers }' "$out.log"; }
lines_of() { grep -cE "$1" "$out.log" || true; }
jq -n --argjson cycles "$cycles" --argjson before "$before" --argjson after "$last" --arg done "$(numbers_of 'render thread done')" \
  --arg balance "$(numbers_of 'lifecycle balanced, refused')" --argjson attached "$(lines_of 'surface attached')" \
  --argjson released "$(lines_of 'surface released')" --argjson failed "$(lines_of 'frame failed|attach failed')" \
  '{cycles: $cycles, warmup: 3, before: $before, after: $after, attached: $attached, released: $released, failed_frames: $failed,
    attaches_releases: $done, balanced_refused: $balance}' > "$out"
cat "$out"
jq -r '(select(.failed_frames != 0) | "\(.failed_frames) frames or attaches failed"),
  (select(.balanced_refused != "1 0") | "the lifecycle is not balanced, or events were refused: \(.balanced_refused)"),
  (select(.attached < 2 * (.cycles + .warmup) + 1) | "only \(.attached) surfaces in \(.cycles + .warmup) rounds"),
  (select(.attached != .released) | "\(.attached) surfaces were attached and \(.released) released"),
  (select(.after.fds > .before.fds) | "descriptors grow from \(.before.fds) to \(.after.fds)"),
  (select(.after.driver_fds >= .before.driver_fds + .cycles) | "descriptors of the graphics driver grow from \(.before.driver_fds) to \(.after.driver_fds)"),
  (select(.after.threads > .before.threads) | "threads grow from \(.before.threads) to \(.after.threads)")
  | "FAIL android cycles: \(.)"' "$out" > "$work/faults"
cat "$work/faults"
[ ! -s "$work/faults" ] && [ ! -e "$work/hung" ]
