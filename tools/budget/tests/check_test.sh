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
