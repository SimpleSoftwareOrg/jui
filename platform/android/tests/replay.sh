#!/usr/bin/env bash
# platform/android/tests/replay.sh APK RECORDING_APK JUI_REPLAY: the two builds of the app and the replay ring (docs/linux.md, "Replay"), on the
# device adb talks to, with debug.jui.replay set to 1. The demo agent's gallery comes from platform/android/serve.mjs.
#   1. APK (//platform/android:jui_apk, no recorder) draws the gallery and says in its log that it has no recorder; it uploads nothing;
#   2. RECORDING_APK (//platform/android:jui_recording_apk) says no such thing; the Primary button is tapped, and the ring arrives at the server when the
#      session ends. Android keeps an app that is left, and its session goes on; a change between day and night ends the activity and starts it
#      anew, and then the ring is sent;
#   3. JUI_REPLAY (//platform/linux:jui-replay) plays that ring against the session's messages and reaches every recorded digest.
# Prints one `ok`/`FAIL` line per check, and both logs when one fails. Exit 0 when every check holds. Needs adb, node and an emulator that has
# booted (platform/android/tests/emulator.sh starts one).
set -euo pipefail
apk="$1" recording="$2" player="$3"
root="$(cd "$(dirname "$0")/../../.." && pwd)"
package=dev.jui.gallery
activity="$package/android.app.NativeActivity"
port=8040
work="$(mktemp -d)"
failed=0
mkdir "$work/kept"

node "$root/platform/android/serve.mjs" --port "$port" --replays "$work/kept" > "$work/agent.log" 2>&1 &
agent=$!
trap 'adb shell setprop debug.jui.replay 0 > /dev/null 2>&1 || true; adb shell cmd uimode night no > /dev/null 2>&1 || true; kill "$agent" 2> /dev/null || true; rm -rf "$work"' EXIT

check() {
  if [ "$2" = 1 ]; then echo "ok   android replay: $1"; else echo "FAIL android replay: $1"; failed=1; fi
}

holds() { "$@" > /dev/null 2>&1 && echo 1 || echo 0; }

exec {errors}>&2 # also for what runs with its own words thrown away
adb() { # every call of adb ends, with its answer or after two minutes with a line
  local code=0
  timeout --foreground 120 adb "$@" < /dev/null || code=$?
  [ "$code" != 124 ] || echo "FAIL android replay: no answer in 120 s from adb $*" | tee -a "$work/hung" >&"$errors"
  return "$code"
}

comes() { # comes SECONDS NUMBER PATTERN: NUMBER lines of the agent's log hold PATTERN, or do so within SECONDS
  local lines follower code=0
  exec {lines}< <(exec tail -n +1 -f "$work/agent.log")
  follower=$!
  timeout "$1" grep -E -m "$2" "$3" <&"$lines" > "$work/came" || code=1
  kill "$follower"
  exec {lines}<&-
  return "$code"
}

within() { # within SECONDS COMMAND...: asks until COMMAND holds, for so many seconds in all
  timeout "$1" bash -c 'until "$@"; do :; done' within "${@:2}"
}

app_says() { adb logcat -d > "$work/app.log" 2> /dev/null; grep -q "$1" "$work/app.log"; }

button() { # the centre of the Primary button in the accessibility tree
  adb shell "rm -f /sdcard/jui-tree.xml; uiautomator dump /sdcard/jui-tree.xml" > /dev/null 2>&1 && adb shell cat /sdcard/jui-tree.xml > "$work/tree.xml" || return 1
  python3 -I - "$work/tree.xml" << 'PY'
import re, sys, xml.etree.ElementTree as tree
for node in tree.parse(sys.argv[1]).iter("node"):
    named = "".join((inner.get("text") or "") + (inner.get("content-desc") or "") for inner in node.iter("node"))
    if node.get("class") == "android.widget.Button" and named.startswith("Primary"):
        left, top, right, bottom = map(int, re.findall(r"-?\d+", node.get("bounds")))
        print((left + right) // 2, (top + bottom) // 2)
        sys.exit(0)
sys.exit(1)
PY
}

export work errors
export -f adb button # for `within`

open_app() { adb logcat -c; adb shell am start -W -n "$activity" > /dev/null; }

end_session() { # a change to night and back: the activity is ended and started anew, once each
  adb shell cmd uimode night yes > /dev/null
  timeout 20 adb logcat -m 1 -e "agent thread done" > /dev/null
}

install() {
  adb uninstall "$package" > /dev/null 2>&1 || true
  adb install -r "$1" > /dev/null
}

comes 10 1 "^serve:" || { cat "$work/agent.log"; echo "FAIL android replay: the demo agent does not serve"; exit 1; }
adb wait-for-device
adb shell input keyevent KEYCODE_WAKEUP
adb shell wm dismiss-keyguard > /dev/null 2>&1 || true
adb shell setprop debug.jui.screen gallery
adb shell setprop debug.jui.replay 1
adb shell cmd uimode night no > /dev/null

install "$apk"
open_app
check "the normal app draws the gallery" "$(holds within 80 button)"
check "it says that it has no recorder" "$(holds app_says 'this build has no recorder')"
check "its session ends" "$(holds end_session)"
# the next session begins when the one before is wholly over, its upload included
next="$(holds comes 20 2 '^GET /gallery.jsonl 200 session started')"
adb shell am force-stop "$package"
adb shell cmd uimode night no > /dev/null
check "it uploads nothing" "$([ "$next" = 1 ] && ! grep -q 'replay ring' "$work/agent.log" && echo 1 || echo 0)"

install "$recording"
open_app
check "the recording app draws the gallery" "$(holds within 80 button)"
check "it does not say that it has no recorder" "$(holds app_says 'this build has no recorder' | tr 01 10)"
# shellcheck disable=SC2046
adb shell input tap $(button || echo 1 1)
check "the agent hears the tap" "$(holds comes 20 1 'action .*button_primary')"
end_session || true
check "the end of its session brings the ring" "$(comes 20 1 'replay ring .*, kept$' && compgen -G "$work/kept/*.log" > /dev/null && echo 1 || echo 0)"
kept=("$work/kept/"*.log)
"$player" --theme material --fonts "$root/tools/fonts/chunks" --replay "${kept[0]}" --session "${kept[0]%.log}.jsonl" > "$work/player.log" 2>&1 && same=1 || same=0
check "jui-replay reaches every recorded digest: $(grep -m 1 'jui: replay' "$work/player.log" || echo nothing)" "$same"
[ ! -e "$work/hung" ] || failed=1 # a call without an answer is red, whatever the checks made of it
if [ "$failed" = 1 ]; then
  adb logcat -d > "$work/app.log" || true
  grep -iE 'jui|DEBUG' "$work/app.log" | tail -n 60 || true
  cat "$work/agent.log" "$work/player.log"
fi
exit "$failed"
