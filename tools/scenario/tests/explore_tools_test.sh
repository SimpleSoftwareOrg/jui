#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
tool="$root/tools/scenario/tests/explore_tools.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

make_tree() {
  local dest="$1"
  mkdir -p "$dest/tools/scenario/explore/charters"
  echo '{}' > "$dest/tools/scenario/explore/charters/sample.json"
}

fail() {
  echo "explore_tools_test: $1" >&2
  exit 1
}

empty="$work/empty"
make_tree "$empty"
output="$(OUT="$work/out_empty" "$tool" "$empty" 2>&1)" || fail "empty tree with charters failed: $output"
grep -q 'ran 0 explore tool tests' <<< "$output" || fail "empty tree did not print count 0: $output"

new_folder="$work/new_folder"
make_tree "$new_folder"
mkdir -p "$new_folder/tools/scenario/explore/alpha/tests" "$new_folder/tools/scenario/explore/app/beta/tests"
echo 'export const alpha = 1;' > "$new_folder/tools/scenario/explore/alpha/alpha.mjs"
printf 'import { writeFileSync } from "node:fs";\nwriteFileSync(process.argv[2] + "/ran", "alpha");\n' > "$new_folder/tools/scenario/explore/alpha/tests/alpha_test.mjs"
echo 'export const beta = 1;' > "$new_folder/tools/scenario/explore/app/beta/beta.mjs"
printf 'import { writeFileSync } from "node:fs";\nwriteFileSync(process.argv[2] + "/ran", "beta");\n' > "$new_folder/tools/scenario/explore/app/beta/tests/beta_test.mjs"
output="$(OUT="$work/out_new" "$tool" "$new_folder" 2>&1)" || fail "new folders failed: $output"
grep -q 'ran 2 explore tool tests' <<< "$output" || fail "new folders did not print count 2: $output"
[ -f "$work/out_new/tools_scenario_explore_alpha/alpha_test/ran" ] || fail "a_test_in_a_new_folder_runs_without_a_change_here: alpha_test did not run"
[ -f "$work/out_new/tools_scenario_explore_app_beta/beta_test/ran" ] || fail "a_test_in_a_new_folder_runs_without_a_change_here: beta_test did not run"

missing="$work/missing"
make_tree "$missing"
mkdir -p "$missing/tools/scenario/explore/no_test_tool" "$missing/tools/scenario/explore/app/no_test_app"
echo 'export const one = 1;' > "$missing/tools/scenario/explore/no_test_tool/tool.mjs"
echo 'export const two = 2;' > "$missing/tools/scenario/explore/app/no_test_app/tool.mjs"
code=0
output="$(OUT="$work/out_missing" "$tool" "$missing" 2>&1)" || code=$?
[ "$code" != 0 ] || fail "a_tool_without_a_test_is_red: exited 0"
grep -q 'no_test_tool' <<< "$output" || fail "a_tool_without_a_test_is_red: missing no_test_tool in: $output"
grep -q 'no_test_app' <<< "$output" || fail "a_tool_without_a_test_is_red: missing no_test_app in: $output"

failing="$work/failing"
make_tree "$failing"
mkdir -p "$failing/tools/scenario/explore/bad/tests"
echo 'export const bad = 1;' > "$failing/tools/scenario/explore/bad/bad.mjs"
printf 'console.error("boom"); process.exit(1);\n' > "$failing/tools/scenario/explore/bad/tests/bad_test.mjs"
code=0
output="$(OUT="$work/out_failing" "$tool" "$failing" 2>&1)" || code=$?
[ "$code" != 0 ] || fail "a_failing_test_in_a_folder_fails_the_self_test: exited 0"
grep -q 'bad_test.mjs failed' <<< "$output" || fail "a_failing_test_in_a_folder_fails_the_self_test: missing test name in: $output"
grep -q 'boom' <<< "$output" || fail "a_failing_test_in_a_folder_fails_the_self_test: missing test output in: $output"

app_with_test="$work/app_with_test"
make_tree "$app_with_test"
mkdir -p "$app_with_test/tools/scenario/explore/app/tests" "$app_with_test/tools/scenario/explore/app/beta/tests"
echo 'export const walk = 1;' > "$app_with_test/tools/scenario/explore/app/walk.mjs"
printf 'import { writeFileSync } from "node:fs";\nwriteFileSync(process.argv[2] + "/ran", "walk");\n' > "$app_with_test/tools/scenario/explore/app/tests/walk_test.mjs"
echo 'export const beta = 1;' > "$app_with_test/tools/scenario/explore/app/beta/beta.mjs"
printf 'import { writeFileSync } from "node:fs";\nwriteFileSync(process.argv[2] + "/ran", "beta");\n' > "$app_with_test/tools/scenario/explore/app/beta/tests/beta_test.mjs"
output="$(OUT="$work/out_app_with" "$tool" "$app_with_test" 2>&1)" || fail "explore/app with test failed: $output"
grep -q 'ran 2 explore tool tests' <<< "$output" || fail "explore/app with test did not print count 2: $output"
[ -f "$work/out_app_with/tools_scenario_explore_app/walk_test/ran" ] || fail "explore/app/tests/walk_test.mjs did not run"
[ -f "$work/out_app_with/tools_scenario_explore_app_beta/beta_test/ran" ] || fail "explore/app/beta/tests/beta_test.mjs did not run"
! grep -q 'explore/app/tests' <<< "$output" || fail "explore/app/tests was treated as a tool: $output"

app_missing="$work/app_missing"
make_tree "$app_missing"
mkdir -p "$app_missing/tools/scenario/explore/app"
echo 'export const walk = 1;' > "$app_missing/tools/scenario/explore/app/walk.mjs"
code=0
output="$(OUT="$work/out_app_missing" "$tool" "$app_missing" 2>&1)" || code=$?
[ "$code" != 0 ] || fail "explore/app without test exited 0"
grep -q 'tools/scenario/explore/app' <<< "$output" || fail "explore/app without test missing name in: $output"

echo "explore_tools_test: ok"
