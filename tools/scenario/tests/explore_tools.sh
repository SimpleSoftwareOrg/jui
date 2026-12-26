#!/usr/bin/env bash
set -euo pipefail
root="${1:-$(cd "$(dirname "$0")/../../.." && pwd)}"
out="${OUT:-$root/buck-out/scenarios/self_test/explore_tests}"
mkdir -p "$out"
ran=0
failed=0
shopt -s nullglob
for dir in "$root"/tools/scenario/explore/* "$root"/tools/scenario/explore/app/*; do
  [ -d "$dir" ] || continue
  [ "$dir" = "$root/tools/scenario/explore/app/tests" ] && continue
  label="${dir#"$root/"}"
  tests=("$dir"/tests/*_test.mjs)
  if [ "${#tests[@]}" -eq 0 ]; then
    if [ "$dir" = "$root/tools/scenario/explore/app" ]; then
      found="$(find "$dir" -maxdepth 1 -name '*.mjs' -print -quit)"
    else
      found="$(find "$dir" -name '*.mjs' -print -quit)"
    fi
    if [ -n "$found" ]; then
      echo "self_test: $label: has .mjs files but no tests/*_test.mjs" >&2
      failed=1
    fi
    continue
  fi
  for test in "${tests[@]}"; do
    test_label="${test#"$root/"}"
    test_out="$out/${label//\//_}/$(basename "$test" .mjs)"
    mkdir -p "$test_out"
    if ! RUNNER="${RUNNER:-}" OUT="$test_out" node "$test" "$test_out" > "$test_out.report" 2>&1; then
      cat "$test_out.report" >&2
      echo "self_test: $test_label failed" >&2
      failed=1
    fi
    ran=$((ran + 1))
  done
done
shopt -u nullglob
echo "self_test: ran $ran explore tool tests"
[ "$failed" = 0 ]
