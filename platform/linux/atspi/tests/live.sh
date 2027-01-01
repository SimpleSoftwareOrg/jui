#!/usr/bin/env bash
# platform/linux/atspi/tests/live.sh CHECK AGENT_LOG: reads and presses the window of jui-linux over AT-SPI, as a screen reader does, with busctl
# (systemd) and jq. Runs under the session bus on which the window is (smoke.sh starts one for each check).
#   tree     the gallery: the application and its frame, the Primary button (focusable, extents, the action click) and an editable text field; presses Primary, and the agent hears of it
#   value    the edit screen: sets the text field in three calls one right after the other and presses Save at once; the action in AGENT_LOG has the whole value
#   covered  the overlay screen: a button under an open dialog answers false and nothing of it reaches the agent; once the dialog is closed it answers true
# Prints one line for each check; exit 0 when all hold.
set -euo pipefail
export LC_ALL=C
[ $# = 2 ] && [ -f "$2" ] || { echo "usage: live.sh tree|value|covered AGENT_LOG" >&2; exit 2; }
check="$1" log="$2"
face=org.a11y.atspi
export face
button=43 entry=79 frame=23 editable=7 focusable=11 # AtspiRole and AtspiStateType
work="$(mktemp -d)"
trap 'rm -r "$work"' EXIT
failed=0
report() { # report NAME COMMAND...
  local name="$1"
  shift
  if "$@"; then echo "ok   atspi-$check: $name"; else echo "FAIL atspi-$check: $name"; failed=1; fi
}
soon() { # soon COMMAND...: tries it up to 100 times
  local _
  for _ in {1..100}; do
    ! "$@" || return 0
    sleep 0.1
  done
  return 1
}
ask() { busctl --address="$address" --json=short -- "$@" 2> /dev/null; } # ask call|get-property NAME PATH INTERFACE...
object() { # object FOLDER KEY NAME PATH: a file FOLDER/KEY of one line with the place in the tree, what it is and its children
  local folder="$1" key="$2" at=("$3" "$4" "$face.Accessible") kids role name
  kids="$(ask call "${at[@]}" GetChildren)" && role="$(ask call "${at[@]}" GetRole)" && name="$(ask get-property "${at[@]}" Name)" || return 1
  printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$key" "$3" "$4" "$role" "$name" "$kids" > "$folder/$key"
}
export -f ask object
window() { # the application JUI on the desktop: its bus name and path
  local name path
  while read -r name path; do
    [ "$(ask get-property "$name" "$path" "$face.Accessible" Name | jq -r .data)" != JUI ] || { echo "$name $path"; return 0; }
  done < <(ask call "$face.Registry" /org/a11y/atspi/accessible/root "$face.Accessible" GetChildren | jq -r '.data[0][] | join(" ")')
  return 1
}
walk() { # walk: the whole tree into $work/tree, in reading order: key, bus name, path, role, name. Fails when the tree changed meanwhile
  local top
  top="$(window)" || return 1
  echo "1 $top" > "$work/level"
  : > "$work/found"
  while [ -s "$work/level" ]; do
    rm -rf "$work/each" && mkdir "$work/each" # a file each: eight writers of one file tear a long line
    xargs -P 8 -L 1 bash -c 'object "$@"' object "$work/each" < "$work/level" || return 1
    find "$work/each" -type f -exec cat {} + > "$work/objects"
    jq -nrR 'inputs | split("\t") | [.[0:3][], (.[3:5][] | fromjson | .data | if type == "array" then .[0] else . end)] | @tsv' "$work/objects" >> "$work/found" || return 1
    jq -nrR 'inputs | split("\t") | .[0] as $key | .[5] | fromjson | .data[0] | to_entries[] | "\($key).\(1000 + .key) \(.value | join(" "))"' "$work/objects" > "$work/level" || return 1
  done
  sort "$work/found" > "$work/tree"
}
find_one() { # find_one ROLE PREFIX: bus name and path of the first object with this role whose name starts so
  awk -F'\t' -v role="$1" -v start="$2" '$4 == role && index($5, start) == 1 { print $2, $3; found = 1; exit } END { exit !found }' "$work/tree"
}
on() { # on "NAME PATH" INTERFACE METHOD [ARGUMENT]...: the first value of the answer
  local whom="$1" part="$2"
  shift 2
  ask call "${whom% *}" "${whom#* }" "$face.$part" "$@" | jq -r '.data[0]'
}
press() { [ "$(on "$1" Action DoAction i 0)" = true ]; }
refuses() { [ "$(on "$1" Action DoAction i 0)" = false ]; }
has_state() { ask call "${1% *}" "${1#* }" "$face.Accessible" GetState | jq -e --argjson bit "$2" '.data[0][0] / pow(2; $bit) | floor % 2 == 1' > /dev/null; }
wide() { ask call "${1% *}" "${1#* }" "$face.Component" GetExtents u 1 | jq -e '.data[0][2] > 0' > /dev/null; }
clicks() { [ "$(on "$1" Action GetName i 0)" = click ]; }
offers() { ask call "${1% *}" "${1#* }" "$face.Accessible" GetInterfaces | jq -e --arg face "$face." '.data[0] | contains([$face + "EditableText", $face + "Text"])' > /dev/null; }
framed() { awk -F'\t' -v role="$frame" 'NR == 2 { good = $4 == role } END { exit !good }' "$work/tree"; }
shows() { walk && find_one "$1" "$2" > "$work/$3"; } # shows ROLE PREFIX FILE: the tree has it now, and FILE names it
sets() { [ "$(on "$1" EditableText SetTextContents s Bus)" = true ] && [ "$(on "$1" EditableText InsertText isi 3 " val" 4)" = true ] && [ "$(on "$1" EditableText InsertText isi 7 ue 2)" = true ]; }
reads() { shows "$entry" "$1" field && [ "$(on "$(< "$work/field")" Text GetText ii 0 -1)" = "Bus value" ]; }
count() { grep -cF "$1" "$log" || true; }
more() { [ "$(count "$1")" -gt "$2" ]; }
same() { [ "$(count "$1")" = "$2" ]; }

tree_check() {
  local primary field pressed='"sourceComponentId":"button_primary"' before
  before="$(count "$pressed")"
  soon shows "$button" Primary primary || { echo "FAIL atspi-tree: no Primary button on the bus"; failed=1; return; }
  primary="$(< "$work/primary")" field="$(find_one "$entry" "" || true)"
  echo "atspi: $(wc -l < "$work/tree") objects"
  report "its frame is the active window" framed
  report "the Primary button is focusable" has_state "$primary" "$focusable"
  report "the button has extents in the window" wide "$primary"
  report "a text field is an editable entry" has_state "$field" "$editable"
  report "the button's action is click" clicks "$primary"
  report "clicking it through AT-SPI is accepted" press "$primary"
  report "the click reaches the agent" soon more "$pressed" "$before"
}
value_check() {
  local label="Type, then undo and redo" sent='"context":{"name":"Bus value"}' field save before
  before="$(count "$sent")"
  soon shows "$entry" "$label" field || { echo "FAIL atspi-value: no field '$label' on the bus"; failed=1; return; }
  field="$(< "$work/field")" save="$(find_one "$button" Save || true)"
  report "the text field offers EditableText and Text" offers "$field"
  report "the text field is editable" has_state "$field" "$editable"
  report "SetTextContents and two InsertText in a row are accepted" sets "$field"
  report "the Save button is pressed right after them" press "$save"
  report "its action carries the whole value" soon more "$sent" "$before"
  report "the field reads back the text set over the bus" soon reads "$label"
}
closed() { walk && ! find_one "$button" "Keep open" > /dev/null && find_one "$button" Sheet > "$work/under"; }
covered_check() {
  local opened='"sourceComponentId":"sheet_open"' kept='"sourceComponentId":"dialog_keep"' keep before asked
  soon shows "$button" Dialog opener || { echo "FAIL atspi-covered: no Dialog button on the bus"; failed=1; return; }
  report "the button that opens the dialog is pressed" press "$(< "$work/opener")"
  report "the dialog offers its buttons" soon shows "$button" "Keep open" keep
  keep="$(cat "$work/keep")" before="$(count "$opened")" asked="$(count "$kept")"
  find_one "$button" Sheet > "$work/under" || true
  report "the button under the dialog answers false" refuses "$(< "$work/under")"
  report "the dialog's own button is pressed" press "$keep"
  report "its action reaches the agent" soon more "$kept" "$asked"
  report "nothing of the button under it came before" same "$opened" "$before"
  report "the dialog closes" soon closed
  report "the same button answers true afterwards" press "$(< "$work/under")"
  report "its action reaches the agent too" soon more "$opened" "$before"
}

address="$(busctl --user --json=short call org.a11y.Bus /org/a11y/bus org.a11y.Bus GetAddress | jq -r '.data[0]')"
export address
case "$check" in
  tree) tree_check ;;
  value) value_check ;;
  covered) covered_check ;;
  *) echo "live: no check $check" >&2; exit 2 ;;
esac
exit "$failed"
