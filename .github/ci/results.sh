#!/usr/bin/env bash
# .github/ci/results.sh LISTING...: the test results in Buck2 --show-full-output LISTINGs. Every <name>_results file holds one JSON object per
# line; a line with "summary" is not a test. Prints the counts and every test that did not pass. Exit 1 when one did not pass, a results
# file is missing, empty, cut short (its summary counts other tests than it holds) or without a test, or there is no results file at all. A listing
# names only what was built, never a target that the mode skips. A c_model's result counts as one test, which passes when it says "proved"; so does
# the verdict beside the report of a c_sim, which passes when it says "pass". What a c_perf or c_mutants leaves holds no verdict: nothing here judges
# it, so it is red too.
set -euo pipefail
files=0 total=0 passed=0 bad=0
one() { # one TARGET WORD GOOD: a verdict of one word as one test
  files=$((files + 1))
  if [ -z "$2" ]; then echo "  $1: no verdict"; bad=1; return; fi
  total=$((total + 1))
  if [ "$2" = "$3" ]; then passed=$((passed + 1)); else echo "  $1: ${2:0:300}"; fi
}
while read -r target path; do
  case "$target ${path##*/}" in
    *" result.json") one "$target" "$(jq -r '.verdict // ""' "$path" 2> /dev/null || true)" proved; continue ;;
    *" report.txt" | *" verdict") one "$target" "$(cat "${path%/*}/verdict" 2> /dev/null || true)" pass; continue ;;
    *" perf.jsonl") echo "  $target: a c_perf, which nothing here judges"; bad=1; continue ;;
    *" report.json") if [ ! -s "$path" ] || grep -q '"mutants"' "$path"; then echo "  $target: a c_mutants, which nothing here judges"; bad=1; fi; continue ;;
    *_results\ *) ;;
    *) continue ;;
  esac
  files=$((files + 1))
  if [ ! -s "$path" ]; then echo "  $target: no results"; bad=1; continue; fi
  if ! jq -e -s . "$path" > /dev/null 2>&1; then echo "  $target: cut short: a line that is no JSON"; bad=1; continue; fi
  tests="$(jq -s '[.[] | select(has("summary") | not)] | length' "$path")"
  good="$(jq -s '[.[] | select(has("summary") | not) | select(.status == "pass")] | length' "$path")"
  total=$((total + tests)) passed=$((passed + good))
  [ "$tests" -gt 0 ] || { echo "  $target: no test"; bad=1; }
  told="$(jq -r -s '[.[] | select(has("summary")) | .summary.total] | map(tostring) | join(" and ")' "$path")"
  [ "$told" = "$tests" ] || { echo "  $target: cut short: $tests tests, the summary says ${told:-nothing}"; bad=1; }
  jq -r --arg target "$target" 'select(has("summary") | not) | select(.status != "pass") | "  \($target) \(.id): \(.status) \(.reason // "")"' "$path"
done < <(cat "$@")
echo "result files $files, tests $total, passed $passed"
[ "$files" -gt 0 ] && [ "$bad" = 0 ] && [ "$passed" = "$total" ]
