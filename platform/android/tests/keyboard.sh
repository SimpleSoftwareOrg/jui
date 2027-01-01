#!/usr/bin/env bash
# platform/android/tests/keyboard.sh APK OUT: the native host's software keyboard on a real Android image (#283, first slice). Installs APK
# on the device adb talks to (the emulator; ANDROID_SERIAL picks one), serves the demo agent's gallery (platform/android/serve.mjs on
# 127.0.0.1:8040, which the emulator reaches as 10.0.2.2:8040), starts the app and reads its accessibility tree with `uiautomator dump`
# (JuiAccess, the virtual nodes TalkBack reads; a node is named by its own and its children's text). Then, by `adb shell input tap` at a node's centre:
#   0. every node with text starts below the status bar (its inset from dumpsys window): the host applies the window insets;
#   1. the gallery's first text field (class android.widget.EditText): the input method reports the keyboard shown (dumpsys input_method);
#   2. typed text (`input text`) reaches that field's accessibility text;
#   3. the keyboard's Done key hides the keyboard, the text stays, and a tap on the field shows the keyboard again (#1454);
#   4. the Primary button, with the keyboard still up: the keyboard hides and the agent receives the button's action;
#   5. the word typed in 2 and a password typed into the obscured field stand nowhere in the app's log, not letter by letter either.
# Prints one `ok`/`FAIL` line per check and writes OUT (one JSON object with every check) and OUT.log (the app's log and the agent's).
# Exit 0 when every check holds. Needs adb, node and an emulator that already booted (platform/android/tests/emulator.sh starts one).
set -euo pipefail
apk="$1" out="$2"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
package=dev.jui.gallery
activity="$package/android.app.NativeActivity"
port=8040
word=quozjk secret=vexzqh # letters only, words that stand nowhere else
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

exec {errors}>&2 # also for what runs with its own words thrown away
adb() { # every call of adb ends, with its answer or after two minutes with a line
  local code=0
  timeout --foreground 120 adb "$@" < /dev/null || code=$?
  [ "$code" != 124 ] || echo "FAIL android keyboard: no answer in 120 s from adb $*" | tee -a "$work/hung" >&"$errors"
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

# the accessibility tree, when the screen has rested for a second
tree() {
  adb shell "rm -f /sdcard/jui-tree.xml; uiautomator dump /sdcard/jui-tree.xml" > /dev/null 2>&1 && adb shell cat /sdcard/jui-tree.xml > "$work/tree.new" 2> /dev/null &&
    [ -s "$work/tree.new" ] && mv "$work/tree.new" "$work/tree.xml"
}
dump() { within 20 tree || { echo "no accessibility tree in 20 s" >&2; return 1; }; }

centre_of() {
  python3 -I -c '
import re, sys, xml.etree.ElementTree as tree
kind, prefix, hidden = sys.argv[2], sys.argv[3], sys.argv[4] or "false"
for node in tree.parse(sys.argv[1]).iter("node"):
    named = "".join((inner.get("text") or "") + (inner.get("content-desc") or "") for inner in node.iter("node"))
    if node.get("class") == kind and named.startswith(prefix) and node.get("password") == hidden and node.get("package") == "dev.jui.gallery":
        left, top, right, bottom = map(int, re.findall(r"-?\d+", node.get("bounds")))
        if right > left and bottom > top:
            print((left + right) // 2, (top + bottom) // 2)
            break
' "$work/tree.xml" "$1" "$2" "${3:-}"
}

# 1 when the app's own log holds the text $1, whole or one letter in each line
logged() {
  adb logcat -d -v raw --pid="$(adb shell pidof "$package" | tr -d '\r')" > "$work/app.log"
  if grep -q "$1" "$work/app.log" || grep -oE '\b[a-z]\b' "$work/app.log" | tr -d '\n' | grep -q "$1"; then echo 1; else echo 0; fi
}

# the centre of the key at the lower right of the image's own keyboard: Done in a field of one line
done_key() {
  adb shell wm size | tr -d '\r' | awk -F'[ x]' '/Physical/ { print int($(NF - 1) * 0.92), int($NF * 0.957) }'
}

top_of_text() {
  python3 -I -c '
import re, sys, xml.etree.ElementTree as tree
tops = [int(re.findall(r"-?\d+", node.get("bounds"))[1]) for node in tree.parse(sys.argv[1]).iter("node")
        if node.get("package") == "dev.jui.gallery" and ((node.get("text") or "") + (node.get("content-desc") or "")).strip()]
print(min(tops) if tops else -1)
' "$work/tree.xml"
}

status_bar() {
  adb shell dumpsys window | tr -d '\r' | grep -o 'type=statusBars, [^}]*insetsSize=Insets{left=0, top=[0-9]*' | head -1 | grep -o '[0-9]*$'
}

keyboard_shown() {
  local state
  state="$(adb shell dumpsys input_method | tr -d '\r')"
  grep -q 'mInputShown=true' <<< "$state"
}

keyboard_is() { # keyboard_is shown|hidden
  if keyboard_shown; then [ "$1" = shown ]; else [ "$1" = hidden ]; fi
}
wait_for() { within 10 keyboard_is "$1" || { echo "the keyboard is not $1 in 10 s" >&2; return 1; }; }
keyboard_drawn() { adb shell dumpsys window InputMethod | grep -q 'isVisible=true'; }
tree_has() { tree && grep -qE "$1" "$work/tree.xml"; }
page() { # the gallery with what this test touches
  tree && [ -n "$(centre_of android.widget.EditText '')" ] && [ -n "$(centre_of android.widget.Button Primary)" ]
}
export work errors
export -f adb tree centre_of keyboard_shown keyboard_is keyboard_drawn tree_has page # for `within`

comes 5 1 "^serve:" || { cat "$work/agent.log"; echo "FAIL android keyboard: the demo agent does not serve"; exit 1; }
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
if within 60 page; then
  field="$(centre_of android.widget.EditText '')"
  button="$(centre_of android.widget.Button Primary)"
fi
check "the gallery's tree has a text field and the Primary button" "$([ -n "$field" ] && [ -n "$button" ] && echo 1 || echo 0)"
inset="$(status_bar || true)"
top="$(top_of_text)"
echo "status bar ${inset:-?} px, first text at ${top} px"
check "the content starts below the status bar" "$([ -n "$inset" ] && [ "$top" -ge "$inset" ] && echo 1 || echo 0)"

if [ -n "$field" ] && [ -n "$button" ]; then
  wait_for hidden || true
  check "the keyboard is hidden before any tap" "$(keyboard_shown && echo 0 || echo 1)"
  # shellcheck disable=SC2086
  adb shell input tap $field
  check "a tap on the text field shows the keyboard" "$(wait_for shown && echo 1 || echo 0)"
  adb shell input text "$word"
  check "typed text reaches the field" "$(within 40 tree_has "$word" && echo 1 || echo 0)"
  within 10 keyboard_drawn || echo "the window of the keyboard is not visible in 10 s"
  # shellcheck disable=SC2046
  adb shell input tap $(done_key)
  check "Done hides the keyboard" "$(wait_for hidden && echo 1 || echo 0)"
  check "the text is still there after Done" "$(dump && grep -q "$word" "$work/tree.xml" && echo 1 || echo 0)"
  # the page may have moved for the keyboard: the field is where its text is now
  # shellcheck disable=SC2046
  adb shell input tap $(centre_of android.widget.EditText "$word")
  check "a tap on the same field shows the keyboard again" "$(wait_for shown && echo 1 || echo 0)"
  before="$(grep -c '"sourceComponentId":"button_primary"' "$work/agent.log" || true)"
  dump || true
  button="$(centre_of android.widget.Button Primary)"
  # shellcheck disable=SC2086
  [ -z "$button" ] || adb shell input tap $button
  hidden="$(wait_for hidden && echo 1 || echo 0)"
  reached="$(comes 5 "$((before + 1))" '"sourceComponentId":"button_primary"' && echo 1 || echo 0)"
  check "a tap on the Primary button hides the keyboard" "$([ "$hidden" = 1 ] && dump && ! keyboard_shown && echo 1 || echo 0)"
  check "the Primary action reaches the agent" "$reached"
  dump || true
  # shellcheck disable=SC2046
  adb shell input tap $(centre_of android.widget.EditText '' true)
  wait_for shown || true
  adb shell input text "$secret" # comes back when the app has taken every key
  dump || true
  check "the password goes into the obscured field, which has the focus" "$(grep -qE ' focused="true"[^>]* password="true"' "$work/tree.xml" && echo 1 || echo 0)"
  check "the app writes no typed word into the log of the device" "$([ "$(logged "$word")" = 0 ] && echo 1 || echo 0)"
  check "the app writes no typed password into the log of the device" "$([ "$(logged "$secret")" = 0 ] && echo 1 || echo 0)"
  # with the keyboard left open, Android still calls it shown when the next app starts
  # shellcheck disable=SC2046
  adb shell input tap $(done_key)
  check "Done hides the keyboard of the password" "$(wait_for hidden && echo 1 || echo 0)"
fi

adb logcat -d -s jui:V > "$out.log" 2>&1 || true
[ ! -e "$work/hung" ] || failed=1 # a call without an answer is red, whatever the checks made of it
{
  printf '{"target": "android_keyboard", "checks": ['
  (IFS=,; printf '%s' "${results[*]}")
  printf '], "passed": %s}\n' "$([ "$failed" = 0 ] && echo true || echo false)"
} > "$out"
exit "$failed"
