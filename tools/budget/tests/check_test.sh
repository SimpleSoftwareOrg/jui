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

# room NAME WANTED MAIN VALUE [NUMBER]: what a pull request alone says of a size with a budget of 6656, which 0.5 % lets go up to 6689; it passes in every case
room() {
  local number="${5:-gz_bytes}" said
  echo "{\"targets\": {\"dock\": {\"budgets\": {\"$number\": 6656}}}}" > "$work/dock.json"
  echo "{\"commit\": \"k\", \"targets\": {\"dock\": {\"$number\": $3}}}" > "$work/main.json"
  echo "{\"commit\": \"l\", \"targets\": {\"dock\": {\"$number\": $4}}}" > "$work/pull.json"
  expect "$1: passes" 0 env RAISES="$work/none" JUDGE_ALONE="${ALONE-1}" "$tools/check.sh" "$work/pull.json" "$work/dock.json" "$work/main.json"
  said="$(RAISES="$work/none" JUDGE_ALONE="${ALONE-1}" GITHUB_ACTIONS=true "$tools/check.sh" "$work/pull.json" "$work/dock.json" "$work/main.json" 2>&1 > /dev/null)" || true
  expect "$1: says ${2:-nothing}" 0 test "${said%% B left*}" = "${2:+$2}"
}
warned="::warning title=budget room::dock"
room "a total that changed and has 1 byte left (#1888)" "$warned total_gz_bytes: 1" 6656 6655 total_gz_bytes
room "a total at its budget that did not change (#1891)" "" 6656 6656 total_gz_bytes
room "a total that grew to its budget" "$warned total_gz_bytes: 0" 6000 6656 total_gz_bytes
room "a total with 16 bytes left" "$warned total_gz_bytes: 16" 6000 6640 total_gz_bytes
room "a total with 17 bytes left" "" 6000 6639 total_gz_bytes
room "a size at its budget has the 0.5 % left" "" 6000 6656
room "a size above its budget" "$warned gz_bytes: 6657 is 1 B above its budget 6656, which 0.5 % lets pass; 32" 6000 6657
room "a size at the end of the 0.5 %" "$warned gz_bytes: 6689 is 33 B above its budget 6656, which 0.5 % lets pass; 0" 6000 6689
room "a size that main has above its budget" "budget: dock gz_bytes: 6657 is 1 B above its budget 6656, which 0.5 % lets pass; 32" 6657 6657
room "a size new on main" "budget: dock gz_bytes: 6657 is 1 B above its budget 6656, which 0.5 % lets pass; 32" null 6657
room "a size whose name ends so" "$warned tile_gz_bytes: 6689 is 33 B above its budget 6656, which 0.5 % lets pass; 0" 6600 6689 tile_gz_bytes
room "an Android package" "$warned apk_bytes: 6689 is 33 B above its budget 6656, which 0.5 % lets pass; 0" 6600 6689 apk_bytes
room "a pool that is full on purpose" "" 6000 6656 window_bytes
ALONE="" room "a total in the merge queue" "" 6656 6655 total_gz_bytes
ALONE="" room "a size above its budget in the merge queue" "$warned gz_bytes: 6689 is 33 B above its budget 6656, which 0.5 % lets pass; 0" 6600 6689

# the 0.5 % above the budget of a shipped size: size STATUS NAME NUMBER BUDGET VALUE [BUDGET OF THE BASE]
size() {
  echo "{\"targets\": {\"core\": {\"budgets\": {\"$3\": $4}}}}" > "$work/core.json"
  echo "{\"targets\": {\"core\": {\"budgets\": {\"$3\": ${6:-$4}}}}}" > "$work/base_core.json"
  echo "{\"commit\": \"m\", \"targets\": {\"core\": {\"$3\": $5}}}" > "$work/core_record.json"
  expect "$2" "$1" env BASE_BUDGETS="$work/base_core.json" RAISES="$work/none" "$tools/check.sh" "$work/core_record.json" "$work/core.json"
  cp "$work/out" "$work/said"
}
size 0 "a size at its budget" gz_bytes 139366 139366
size 0 "a size 0.5 % above its budget" gz_bytes 139366 140062
expect "it is shown as above the budget, with what is left" 0 grep -qxF '| core | gz_bytes | 140062 | 139366 | - | ok, 696 B above, 0 B left |' "$work/said"
size 1 "a size one byte above the 0.5 %" gz_bytes 139366 140063
expect "it is named with both numbers" 0 grep -qF 'core gz_bytes: 140063 is over the budget 139366 and the 0.5 % above it (140062)' "$work/said"
for exact in total_gz_bytes owned_ram_bytes cpu_fallback_owned_ram_bytes linear_memory_bytes window_bytes window_used_bytes till_batches frame_us_median till_message_ns work_till_move; do
  size 0 "$exact at its budget" "$exact" 1048576 1048576
  size 1 "$exact has no 0.5 %" "$exact" 1048576 1048577
done
size 0 "a budget raised by more than 0.5 %, and full" gz_bytes 1006 1006 1000
size 1 "a raised budget has no 0.5 % of its own in the same pull request" gz_bytes 1006 1007 1000
expect "it is named as raised" 0 grep -qF 'core gz_bytes: 1007 is over the budget 1006, which this change raises: it holds exactly' "$work/said"
size 1 "a budget raised by 0.5 %" gz_bytes 1005 1005 1000
expect "the raise is refused" 0 grep -qF 'core gz_bytes: the budget is raised by 0.5 % or less, from 1000 to 1005' "$work/said"
size 0 "memory may be raised by less" owned_ram_bytes 1052672 1052672 1048576
size 0 "a lowered budget keeps the 0.5 %" gz_bytes 1000 1005 2000
echo '{"targets": {"core": {"budgets": {"file_bytes": 9}}}}' > "$work/gone.json"
echo '{"commit": "n", "targets": {"core": {"gz_bytes": 1, "file_bytes": 1}}}' > "$work/core_record.json"
expect "a budget taken away from a number that is still measured" 1 env BASE_BUDGETS="$work/base_core.json" "$tools/check.sh" "$work/core_record.json" "$work/gone.json"
cp "$work/out" "$work/said"
expect "it is named" 0 grep -qF 'core gz_bytes: has no budget any more (2000 before), but is still measured' "$work/said"
echo '{"commit": "n", "targets": {"core": {"file_bytes": 1}}}' > "$work/core_record.json"
expect "a budget taken away together with its number" 0 env BASE_BUDGETS="$work/base_core.json" "$tools/check.sh" "$work/core_record.json" "$work/gone.json"
echo '{"targets": {}}' > "$work/no_base.json"
echo '{"commit": "n", "targets": {"core": {"file_bytes": 1}}}' > "$work/core_record.json"
expect "a budget that the base has not" 0 env BASE_BUDGETS="$work/no_base.json" "$tools/check.sh" "$work/core_record.json" "$work/gone.json"

# ten pull requests in a row, each 100 B larger than main: steps BUDGET-FILE-FOLLOWS; prints how many land and where main ends
steps() {
  local budget=100000 next value=100000 landed=0
  for _ in 1 2 3 4 5 6 7 8 9 10; do
    next=$budget
    [ "$1" = no ] || next=$((value + 100))
    echo "{\"targets\": {\"core\": {\"budgets\": {\"gz_bytes\": $budget}}}}" > "$work/base_core.json"
    echo "{\"targets\": {\"core\": {\"budgets\": {\"gz_bytes\": $next}}}}" > "$work/core.json"
    echo "{\"commit\": \"o\", \"targets\": {\"core\": {\"gz_bytes\": $value}}}" > "$work/main.json"
    echo "{\"commit\": \"p\", \"targets\": {\"core\": {\"gz_bytes\": $((value + 100))}}}" > "$work/core_record.json"
    if BASE_BUDGETS="$work/base_core.json" RAISES="$work/none" JUDGE_ALONE=1 "$tools/check.sh" "$work/core_record.json" "$work/core.json" "$work/main.json" > /dev/null 2>&1; then
      value=$((value + 100)) budget=$next landed=$((landed + 1))
    fi
  done
  echo "$landed $value"
}
expect "ten steps of 0.1 %: five land, all together 0.5 %" 0 test "$(steps no)" = "5 100500"
expect "ten steps of 0.1 % that write their number down as the new budget: none lands" 0 test "$(steps yes)" = "0 100000"

# every size of the real file: what its parts may reach with their 0.5 % stays under the total, and the recording core under its own two
expect "the parts of the web's total fit under it" 0 jq -e -L "$tools" 'include "tolerance"; .targets.wasm32.budgets
  | allowed("gz_bytes"; .gz_bytes) + allowed("js_gz_bytes"; .js_gz_bytes) <= allowed("total_gz_bytes"; .total_gz_bytes)' "$tools/../../budgets.json"

# early.sh judges one job's numbers: the same 0.5 %, said aloud
mkdir -p "$work/job" && echo '{"targets": {"core": {"budgets": {"gz_bytes": 1000}}, "other": {"budgets": {"gz_bytes": 1}}}}' > "$work/job/budgets.json"
echo '{"target": "core", "gz_bytes": 1005}' > "$work/job/inside.json"
echo '{"target": "core", "gz_bytes": 1006}' > "$work/job/outside.json"
early() { (cd "$work/job" && "$(cd "$tools" && pwd)/early.sh" "$1"); }
expect "a job's size 0.5 % above its budget" 0 early inside.json
cp "$work/out" "$work/said"
expect "the job says so" 0 grep -qF 'core gz_bytes: 1005 is 5 B above its budget 1000' "$work/said"
expect "a job's size above that" 1 early outside.json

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
