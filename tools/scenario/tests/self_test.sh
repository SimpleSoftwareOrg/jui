#!/usr/bin/env bash
# tools/scenario/tests/self_test.sh: a scenario that must fail does, and its report shows the first differing display-list record,
# the expected, actual and diff images, and the expected and actual action. RUNNER as for run.sh.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="${OUT:-$root/buck-out/scenarios}/self_test"
rm -rf "$work"
mkdir -p "$work/case/goldens"
sed -e 's/"name": "pay", "surfaceId"/"name": "refund", "surfaceId"/' "$root/scenarios/basic/button.jsonl" > "$work/case/wrong.jsonl"
for theme in ant-light-comfortable ant-dark-comfortable material-light-comfortable material-dark-comfortable; do
  cp "$root/scenarios/basic/goldens/button.pressed.$theme.png" "$work/case/goldens/wrong.variants.$theme.png"
  cp "$root/scenarios/basic/goldens/button.pressed.$theme.png" "$work/case/goldens/wrong.pressed.$theme.png"
  cp "$root/scenarios/basic/goldens/button.focused.$theme.png" "$work/case/goldens/wrong.focused.$theme.png"
done
for family in ant-comfortable material-comfortable; do
  cp "$root/scenarios/basic/goldens/button.pressed.$family.list" "$work/case/goldens/wrong.variants.$family.list"
  cp "$root/scenarios/basic/goldens/button.pressed.$family.list" "$work/case/goldens/wrong.pressed.$family.list"
  cp "$root/scenarios/basic/goldens/button.focused.$family.list" "$work/case/goldens/wrong.focused.$family.list"
done
code=0
OUT="$work/out" "$root/tools/scenario/run.sh" "$work/case/wrong.jsonl" > "$work/report" || code=$?
fail() { echo "self_test: $1" >&2; cat "$work/report" >&2; exit 1; }
[ "$code" = 1 ] || fail "the wrong scenario exited $code, not 1"
grep -q 'display list differs at record 1:' "$work/report" || fail "no first differing record"
grep -Eq '    expected: 1 0 0 [0-9]+ 80 1539 0 ""' "$work/report" || fail "no expected record"
grep -Eq '    actual:   1 0 0 [0-9]+ 80 3 0 ""' "$work/report" || fail "no actual record"
grep -q 'wrong.variants.ant-dark-comfortable.{expected,actual,diff}.png' "$work/report" || fail "no image paths"
for image in expected actual diff; do
  [ -s "$work/out/case/wrong/ant-dark-comfortable/wrong.variants.ant-dark-comfortable.$image.png" ] || fail "no $image image"
done
grep -q 'actions: expected \[{"name":"refund"' "$work/report" || fail "no expected action"
grep -q 'got \[{"name":"pay"' "$work/report" || fail "no actual action"
node "$root/tools/scenario/tests/compile_test.mjs" > /dev/null || fail "compile_test: the compiler no longer writes the records the protocol writes"
echo "self_test: ok"
