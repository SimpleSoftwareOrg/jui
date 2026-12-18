#!/usr/bin/env bash
# .github/ci/results.sh LISTING...: the test results in Buck2 --show-full-output LISTINGs. Every <name>_results file holds one JSON object per
# line; a line with "summary" is not a test. Prints the counts and every test that did not pass. Exit 1 when one did not pass, a results
# file is missing or empty, or there is no results file at all.
set -euo pipefail
files=0 total=0 passed=0 bad=0
while read -r target path; do
  case "$target" in *_results) ;; *) continue ;; esac
  files=$((files + 1))
  if [ ! -s "$path" ]; then echo "  $target: no results"; bad=1; continue; fi
  tests="$(jq -s '[.[] | select(has("summary") | not)] | length' "$path")"
  good="$(jq -s '[.[] | select(has("summary") | not) | select(.status == "pass")] | length' "$path")"
  total=$((total + tests)) passed=$((passed + good))
  [ "$tests" -gt 0 ] || { echo "  $target: no test"; bad=1; }
  jq -r --arg target "$target" 'select(has("summary") | not) | select(.status != "pass") | "  \($target) \(.id): \(.status) \(.reason // "")"' "$path"
done < <(cat "$@")
echo "result files $files, tests $total, passed $passed"
[ "$files" -gt 0 ] && [ "$bad" = 0 ] && [ "$passed" = "$total" ]
