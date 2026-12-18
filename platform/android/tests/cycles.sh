#!/usr/bin/env bash
# platform/android/tests/cycles.sh APK CYCLES OUT: installs APK on the device adb talks to (an emulator or a phone; ANDROID_SERIAL picks
# one), launches it, and runs CYCLES rounds of: leave to the home screen and come back (pause, stop, window lost; start, resume, window
# made), then rotate the display (window resized, the surface re-created at the new size). After three warm-up rounds and after the last
# round it records the process's PSS (dumpsys meminfo), RSS, open descriptors and threads (/proc, needs `adb root`, as on emulator images), then
# ends the activity with BACK and reads the render thread's own count of attaches, releases and refused events from logcat.
# Writes OUT (one JSON object) and OUT.log (the app's log lines). Exit 0 when every round was seen, the lifecycle stayed balanced,
# nothing was refused, the frames never failed and descriptors and threads did not grow.
set -euo pipefail
apk="$1" cycles="$2" out="$3"
package=dev.jui.gallery
activity="$package/android.app.NativeActivity"
pause="${JUI_CYCLE_PAUSE:-0.8}"

pid_of() { adb shell pidof "$package" | tr -d '\r'; }
proc_count() { adb shell "ls /proc/$1/$2 | wc -l" | tr -d '\r '; }
pss_of() { adb shell dumpsys meminfo "$package" | awk '/TOTAL PSS:/ { print $3; exit } /^ *TOTAL / { print $2; exit }' | tr -d '\r'; }
rss_of() { adb shell "grep VmRSS /proc/$1/status" | awk '{ print $2 }' | tr -d '\r'; }
probe() { local pid; pid="$(pid_of)"; printf '{"pss_kib": %s, "rss_kib": %s, "fds": %s, "threads": %s}' "$(pss_of)" "$(rss_of "$pid")" \
  "$(proc_count "$pid" fd)" "$(proc_count "$pid" task)"; }

adb root > /dev/null 2>&1 || true
adb wait-for-device
adb uninstall "$package" > /dev/null 2>&1 || true
adb install -r "$apk" > /dev/null
adb shell wm user-rotation lock 0
adb shell input keyevent KEYCODE_WAKEUP
adb logcat -G 16M > /dev/null 2>&1 || true
adb logcat -c
adb shell am start -W -n "$activity" > /dev/null
sleep 3
round() {
  adb shell input keyevent KEYCODE_HOME
  sleep "$pause"
  adb shell am start -n "$activity" > /dev/null 2>&1
  sleep "$pause"
  adb shell wm user-rotation lock $(($1 % 2))
  sleep "$pause"
}
warmup=3
for ((number = 1; number <= warmup; number++)); do round "$number"; done
before="$(probe)"
for ((number = warmup + 1; number <= warmup + cycles; number++)); do round "$number"; done
adb shell wm user-rotation lock 0
sleep 2
after="$(probe)"
adb shell input keyevent KEYCODE_BACK
sleep 3
adb logcat -d -s jui:I > "$out.log"
done_line="$(grep 'render thread done' "$out.log" | tail -n 1 | awk '{ print $(NF - 1), $NF }')"
balance_line="$(grep 'lifecycle balanced, refused' "$out.log" | tail -n 1 | awk '{ print $(NF - 1), $NF }')"
jq -n --argjson cycles "$cycles" --argjson before "$before" --argjson after "$after" --arg done "$done_line" --arg balance "$balance_line" \
  --argjson attached "$(grep -c 'surface attached' "$out.log" || true)" --argjson released "$(grep -c 'surface released' "$out.log" || true)" \
  --argjson failed "$(grep -c 'frame failed\|attach failed' "$out.log" || true)" \
  '{cycles: $cycles, warmup: 3, before: $before, after: $after, attached: $attached, released: $released, failed_frames: $failed,
    attaches_releases: $done, balanced_refused: $balance}' > "$out"
cat "$out"
jq -e '.failed_frames == 0 and .balanced_refused == "1 0" and .attached >= 2 * (.cycles + .warmup) + 1 and .attached == .released and .after.fds <= .before.fds
  and .after.threads <= .before.threads' "$out" > /dev/null
