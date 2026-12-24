#!/usr/bin/env bash
# platform/android/tests/keyboard.sh APK OUT: the native host's software keyboard on a real Android image (#283, first slice). Installs APK
# on the device adb talks to (the emulator; ANDROID_SERIAL picks one), serves the demo agent's gallery (platform/android/serve.mjs on
# 127.0.0.1:8040, which the emulator reaches as 10.0.2.2:8040), starts the app and reads its accessibility tree with `uiautomator dump`
# (JuiAccess, the virtual nodes TalkBack reads; a node is named by its own and its children's text). Then, by `adb shell input tap` at a node's centre:
#   1. the gallery's first text field (class android.widget.EditText): the input method reports the keyboard shown (dumpsys input_method);
#   2. typed text (`input text`) reaches that field's accessibility text;
#   3. the keyboard's Done key hides the keyboard, the text stays, and a tap on the field shows the keyboard again (#1454);
#   4. the Primary button, with the keyboard still up: the keyboard hides and the agent receives the button's action.
# Prints one `ok`/`FAIL` line per check and writes OUT (one JSON object with every check) and OUT.log (the app's log and the agent's).
# Exit 0 when every check holds. Needs adb, node and an emulator that already booted (platform/android/tests/emulator.sh starts one).
set -euo pipefail
apk="$1" out="$2"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
package=dev.jui.gallery
activity="$package/android.app.NativeActivity"
port=8040
work="$(mktemp -d)"
results=()
failed=0

node "$root/platform/android/serve.mjs" --port "$port" > "$work/agent.log" 2>&1 &
agent=$!
trap 'kill "$agent" 2> /dev/null || true; cat "$work/agent.log" >> "$out.log" 2> /dev/null || true; rm -rf "$work"' EXIT

check() {
  local name="$1" held="$2"
  if [ "$held" = 1 ]; then echo "ok   android keyboard: $name"; else echo "FAIL android keyboard: $name"; failed=1; fi
  results+=("$(printf '{"check": "%s", "ok": %s}' "$name" "$([ "$held" = 1 ] && echo true || echo false)")")
}

dump() {
  local attempt
  for attempt in 1 2 3; do
    adb shell uiautomator dump /sdcard/jui-tree.xml > /dev/null 2>&1 && adb shell cat /sdcard/jui-tree.xml > "$work/tree.xml" 2> /dev/null && [ -s "$work/tree.xml" ] && return 0
    sleep "$attempt"
  done
  return 1
}

centre_of() {
  python3 -I -c '
import re, sys, xml.etree.ElementTree as tree
kind, prefix = sys.argv[2], sys.argv[3]
for node in tree.parse(sys.argv[1]).iter("node"):
    named = "".join((inner.get("text") or "") + (inner.get("content-desc") or "") for inner in node.iter("node"))
    if node.get("class") == kind and named.startswith(prefix) and node.get("package") == "dev.jui.gallery":
        left, top, right, bottom = map(int, re.findall(r"-?\d+", node.get("bounds")))
        if right > left and bottom > top:
            print((left + right) // 2, (top + bottom) // 2)
            break
' "$work/tree.xml" "$1" "$2"
}

# the centre of the key at the lower right of the image's own keyboard: Done in a field of one line
done_key() {
  adb shell wm size | tr -d '\r' | awk -F'[ x]' '/Physical/ { print int($(NF - 1) * 0.92), int($NF * 0.957) }'
}

keyboard_shown() {
  local state
  state="$(adb shell dumpsys input_method | tr -d '\r')"
  grep -q 'mInputShown=true' <<< "$state"
}

wait_for() {
  local want="$1" tries
  for tries in $(seq 25); do
    if keyboard_shown; then [ "$want" = shown ] && return 0; else [ "$want" = hidden ] && return 0; fi
    sleep 0.4
  done
  return 1
}

for _ in $(seq 50); do grep -q "^serve:" "$work/agent.log" && break; sleep 0.1; done
adb wait-for-device
adb uninstall "$package" > /dev/null 2>&1 || true
adb install -r "$apk" > /dev/null
adb shell settings put secure show_ime_with_hard_keyboard 1
adb shell wm user-rotation lock 0
adb shell input keyevent KEYCODE_WAKEUP
adb shell wm dismiss-keyguard > /dev/null 2>&1 || true
adb shell setprop debug.jui.screen gallery
adb logcat -c
adb shell am start -W -n "$activity" > /dev/null

field=""
button=""
for _ in $(seq 30); do
  if dump; then
    field="$(centre_of android.widget.EditText '')"
    button="$(centre_of android.widget.Button Primary)"
    [ -n "$field" ] && [ -n "$button" ] && break
  fi
  sleep 1
done
check "the gallery's tree has a text field and the Primary button" "$([ -n "$field" ] && [ -n "$button" ] && echo 1 || echo 0)"

if [ -n "$field" ] && [ -n "$button" ]; then
  wait_for hidden || true
  check "the keyboard is hidden before any tap" "$(keyboard_shown && echo 0 || echo 1)"
  # shellcheck disable=SC2086
  adb shell input tap $field
  check "a tap on the text field shows the keyboard" "$(wait_for shown && echo 1 || echo 0)"
  adb shell input text jui283
  typed=0
  for _ in $(seq 20); do
    sleep 1
    dump && grep -q 'jui283' "$work/tree.xml" && typed=1 && break
  done
  check "typed text reaches the field" "$typed"
  for _ in $(seq 25); do adb shell dumpsys window InputMethod | grep -q 'isVisible=true' && break; sleep 0.4; done
  # shellcheck disable=SC2046
  adb shell input tap $(done_key)
  check "Done hides the keyboard" "$(wait_for hidden && echo 1 || echo 0)"
  check "the text is still there after Done" "$(sleep 1; dump && grep -q 'jui283' "$work/tree.xml" && echo 1 || echo 0)"
  # the page may have moved for the keyboard: the field is where its text is now
  # shellcheck disable=SC2046
  adb shell input tap $(centre_of android.widget.EditText jui283)
  check "a tap on the same field shows the keyboard again" "$(wait_for shown && echo 1 || echo 0)"
  before="$(grep -c '"sourceComponentId":"button_primary"' "$work/agent.log" || true)"
  dump || true
  button="$(centre_of android.widget.Button Primary)"
  # shellcheck disable=SC2086
  [ -z "$button" ] || adb shell input tap $button
  check "a tap on the Primary button hides the keyboard" "$(sleep 1; wait_for hidden && echo 1 || echo 0)"
  after="$before"
  for _ in $(seq 25); do
    after="$(grep -c '"sourceComponentId":"button_primary"' "$work/agent.log" || true)"
    [ "$after" -gt "$before" ] && break
    sleep 0.2
  done
  check "the Primary action reaches the agent" "$([ "$after" -gt "$before" ] && echo 1 || echo 0)"
fi

adb logcat -d -s jui:V > "$out.log" 2>&1 || true
{
  printf '{"target": "android_keyboard", "checks": ['
  (IFS=,; printf '%s' "${results[*]}")
  printf '], "passed": %s}\n' "$([ "$failed" = 0 ] && echo true || echo false)"
} > "$out"
exit "$failed"
