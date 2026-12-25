#!/usr/bin/env bash
# tools/budget/tests/check_test.sh: the budget check and the wasm memory reader on fixed inputs. Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
tools="$here/.."
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0

expect() { # expect NAME WANTED-EXIT COMMAND...
  local name="$1" wanted="$2" got=0
  shift 2
  "$@" > "$work/out" 2>&1 || got=$?
  if [ "$got" = "$wanted" ]; then echo "ok   $name"; else echo "FAIL $name: exit $got, wanted $wanted"; sed 's/^/     /' "$work/out"; failed=1; fi
}

cat > "$work/budgets.json" <<'JSON'
{"targets": {"web": {"budgets": {"owned_ram_bytes": 100, "gz_bytes": 50}}, "phone": {"budgets": {"stripped_bytes": 10}}}}
JSON
cat > "$work/raised.json" <<'JSON'
{"targets": {"web": {"budgets": {"owned_ram_bytes": 200, "gz_bytes": 50}}, "phone": {"budgets": {"stripped_bytes": 10}}}}
JSON
echo '{"commit": "a", "targets": {"web": {"owned_ram_bytes": 100, "gz_bytes": 50, "file_bytes": 900}, "phone": {"stripped_bytes": 10}}}' > "$work/within.json"
echo '{"commit": "b", "targets": {"web": {"owned_ram_bytes": 101, "gz_bytes": 50}, "phone": {"stripped_bytes": 10}}}' > "$work/over.json"
echo '{"commit": "c", "targets": {"web": {"owned_ram_bytes": 1, "gz_bytes": 1}}}' > "$work/no-phone.json"
echo '{"commit": "d", "targets": {"web": {"owned_ram_bytes": 1}, "phone": {"stripped_bytes": 1}}}' > "$work/no-gz.json"

expect "at the budget passes" 0 "$tools/check.sh" "$work/within.json" "$work/budgets.json"
expect "one byte over fails" 1 "$tools/check.sh" "$work/over.json" "$work/budgets.json"
expect "over passes once the budget is raised" 0 "$tools/check.sh" "$work/over.json" "$work/raised.json"
expect "a target not measured fails" 1 "$tools/check.sh" "$work/no-phone.json" "$work/budgets.json"
expect "a budgeted number not measured fails" 1 "$tools/check.sh" "$work/no-gz.json" "$work/budgets.json"
expect "a missing previous record is no change" 0 "$tools/check.sh" "$work/within.json" "$work/budgets.json" "$work/none.json"
"$tools/check.sh" "$work/over.json" "$work/raised.json" "$work/within.json" > "$work/table"
expect "the change since the previous record is shown" 0 grep -qF '| web | owned_ram_bytes | 101 | 200 | 1 | ok |' "$work/table"
echo '{"targets": {"work": {"frame": 20, "budgets": {"work_chat_stream": 48.6}}}}' > "$work/work.json"
echo '{"commit": "e", "targets": {"work": {"work_chat_stream": 46.21}}}' > "$work/before.json"
echo '{"commit": "f", "targets": {"work": {"work_chat_stream": 7.3}}}' > "$work/after.json"
"$tools/check.sh" "$work/after.json" "$work/work.json" "$work/before.json" > "$work/table"
expect "work is shown as a share of a frame" 0 grep -qxF '| work | work_chat_stream | 7.3 | 48.6 | -38.91 | ok, 37 % of a frame |' "$work/table"
expect "the over number is named" 0 sh -c "'$tools/check.sh' '$work/over.json' '$work/budgets.json' 2>&1 >/dev/null | grep -qF 'web owned_ram_bytes: 101 is over the budget 100'"

# work of a pull request alone: main plus 2 %, at least 0.05 M, a raise above it, never above the ceiling; in the merge queue the ceiling alone
mkdir "$work/none" "$work/raise" "$work/bad"
echo 'work_chat_stream 8 a dearer layout (#1)' > "$work/raise/1"
echo 'work_chat_stream 8' > "$work/bad/1"
echo '{"commit": "g", "targets": {"work": {"work_chat_stream": 7}}}' > "$work/base.json"
echo '{"commit": "h", "targets": {"work": {"work_chat_stream": 7.9}}}' > "$work/dearer.json"
alone() { RAISES="$work/$1" JUDGE_ALONE=1 "$tools/check.sh" "$work/dearer.json" "$work/work.json" "$work/$2"; }
expect "work over main plus 2 % fails a pull request" 1 alone none base.json
expect "a raise with its reason lets it pass" 0 alone raise base.json
expect "a raise without a reason is an error" 1 alone bad base.json
expect "without a number of main the ceiling alone counts" 0 alone none none.json
expect "the merge queue holds to the ceiling alone" 0 env RAISES="$work/none" "$tools/check.sh" "$work/dearer.json" "$work/work.json" "$work/base.json"
# edge NAME STATUS MAIN VALUE: a pull request alone with no raise
edge() {
  echo "{\"commit\": \"i\", \"targets\": {\"work\": {\"work_chat_stream\": $3}}}" > "$work/main.json"
  echo "{\"commit\": \"j\", \"targets\": {\"work\": {\"work_chat_stream\": $4}}}" > "$work/pull.json"
  expect "$1" "$2" env RAISES="$work/none" JUDGE_ALONE=1 "$tools/check.sh" "$work/pull.json" "$work/work.json" "$work/main.json"
}
edge "2 % over main passes" 0 10 10.2
edge "more than 2 % over main fails" 1 10 10.21
edge "a small number may grow by 0.05 M" 0 0.38 0.43
edge "a small number may not grow by more" 1 0.38 0.431
expect "a raise that main has caught up with is spent" 0 sh -c "RAISES='$work/raise' JUDGE_ALONE=1 '$tools/check.sh' '$work/dearer.json' '$work/work.json' '$work/dearer.json' 2>&1 >/dev/null | grep -qF 'spent, delete me'"

# room NAME WANTED MAIN VALUE [NUMBER]: what a pull request alone says of a size with a budget of 6656; it passes in every case
room() {
  local number="${5:-gz_bytes}" said
  echo "{\"targets\": {\"dock\": {\"budgets\": {\"$number\": 6656}}}}" > "$work/dock.json"
  echo "{\"commit\": \"k\", \"targets\": {\"dock\": {\"$number\": $3}}}" > "$work/main.json"
  echo "{\"commit\": \"l\", \"targets\": {\"dock\": {\"$number\": $4}}}" > "$work/pull.json"
  expect "$1: passes" 0 env RAISES="$work/none" JUDGE_ALONE="${ALONE-1}" "$tools/check.sh" "$work/pull.json" "$work/dock.json" "$work/main.json"
  said="$(RAISES="$work/none" JUDGE_ALONE="${ALONE-1}" GITHUB_ACTIONS=true "$tools/check.sh" "$work/pull.json" "$work/dock.json" "$work/main.json" 2>&1 > /dev/null)"
  expect "$1: says ${2:-nothing}" 0 test "${said%% B left*}" = "${2:+::warning title=budget room::dock $number: $2}"
}
room "a size that changed and has 1 byte left (#1888)" 1 6656 6655
room "a size at its budget that did not change (#1891)" "" 6656 6656
room "a size that grew to its budget" 0 6000 6656
room "a size with 16 bytes left" 16 6000 6640
room "a size with 17 bytes left" "" 6000 6639
room "a size new on main" "" null 6656
room "a size whose name ends so" 1 6600 6655 tile_gz_bytes
room "a stripped size" 1 6600 6655 stripped_bytes
room "a file" 1 6600 6655 file_bytes
room "a pool that is full on purpose" "" 6000 6656 window_bytes
ALONE="" room "the merge queue" "" 6656 6655

memory() { printf '%s\n' "$1" | awk -f "$tools/wasm_memory.awk"; }
expect "wasm memory of 2 pages" 0 test "$(memory '0 97 115 109 1 0 0 0 1 4 1 96 0 0 5 4 1 1 2 2')" = 131072
expect "wasm memory of 300 pages (two-byte LEB128)" 0 test "$(memory '0 97 115 109 1 0 0 0 5 4 1 0 172 2')" = 19660800
expect "imported wasm memory of 16 pages after a function import" 0 test "$(memory '0 97 115 109 1 0 0 0 2 16 2 1 101 1 102 0 0 3 101 110 118 1 109 2 1 16 16')" = 1048576
expect "wasm module without memory" 0 test "$(memory '0 97 115 109 1 0 0 0 1 4 1 96 0 0')" = 0

echo '{"target": "web", "owned_ram_bytes": 3}' > "$work/web.json"
echo '{"target": "phone", "stripped_bytes": 4}' > "$work/phone.json"
expect "a record joins the fragments" 0 sh -c "'$tools/record.sh' sha '$work/web.json' '$work/phone.json' | jq -e '.commit == \"sha\" and .targets.web.owned_ram_bytes == 3 and .targets.phone.stripped_bytes == 4'"
expect "a target measured twice is refused" 5 "$tools/record.sh" sha "$work/web.json" "$work/web.json"
exit "$failed"
