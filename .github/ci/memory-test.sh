#!/usr/bin/env bash
# .github/ci/memory-test.sh: what memory.sh forgives, and what it does not, with made-up results.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0 cases=0 a=jui//a:a_test_results slow="a/slow: fail timeout after 120 s"
printf '# why\n%s a/slow  many steps\n' "$a" > "$work/list"
: > "$work/none"
printf '%s %s/a_results\n' "$a" "$work" > "$work/listing"
said() { # said STATUS LINE...: a results.sh that prints these lines and ends so
  local status="$1"
  shift
  { echo '#!/bin/sh'; echo "cat <<'END'"; [ $# = 0 ] || printf '%s\n' "$@"; echo END; echo "exit $status"; } > "$work/results"
  chmod +x "$work/results"
}
expect() { # expect WHAT CODE WORDS [LIST]
  local code=0 told
  cases=$((cases + 1))
  told="$(RESULTS="${results-$work/results}" "$here/memory.sh" "$work/listing" "$work/out" "$work/${4:-list}" 2>&1)" || code=$?
  if [ "$code" != "$2" ] || [[ "$told" != *"$3"* ]]; then echo "memory-test: $1: exit $code, $told"; fail=1; fi
}
echo '{"id": "a/slow", "status": "fail"}' > "$work/a_results"
said 0 "result files 1, tests 2, passed 2"; expect "every test passed" 0 "passed 2"
said 1 "  $a $slow" "result files 1, tests 2, passed 1"; expect "the test of the list ran out of time" 0 "left out, too slow here"
expect "the same without a list" 1 "FAIL  $a a/slow" none
said 1 "  $a a/slow: fail 1 of 3 checks failed" "result files 1, tests 2, passed 1"; expect "it failed in another way" 1 "FAIL  $a a/slow"
said 1 "  $a a/slower: fail timeout after 120 s" "result files 1, tests 2, passed 1"; expect "another test ran out of time" 1 "FAIL  $a a/slower"
said 1 "  $a $slow" "  $a a/b: fail read of a byte nobody wrote" "result files 1, tests 2, passed 0"; expect "a finding beside it" 1 "FAIL  $a a/b"
said 1 "  $a: no results" "result files 1, tests 0, passed 0"; expect "a results file that is not there" 1 "FAIL  $a: no results"
said 5 "  $a $slow"; expect "results.sh stopped after the forgiven test" 1 "did not come to its end (exit 5)"
said 0 "  $a $slow"; expect "no last line, and the exit says good" 1 "did not come to its end (exit 0)"
said 5; expect "results.sh said nothing" 1 "did not come to its end"
said 1 "result files 0, tests 0, passed 0"; expect "nothing was built" 1 "ended with 1 and names no test"
echo '{"id": "a/other", "status": "pass"}' > "$work/a_results"
said 0 "result files 1, tests 1, passed 1"; expect "a row whose test is gone" 1 "a/slow: memory-left.txt names it"
: > "$work/listing"; expect "a row whose target is gone" 1 "a/slow: memory-left.txt names it"
printf '%s %s/a_results\n' "$a" "$work" > "$work/listing"
printf '%s\n' '{"id": "a/slow", "status": "fail", "reason": "timeout after 120 s"}' '{"id": "a/b", "status": "pass"}' '{"summary": {"total": 2}}' > "$work/a_results"
results="$here/results.sh"; expect "the real results.sh" 0 "left out, too slow here"
sed -i '$d' "$work/a_results"; expect "the real one, cut short" 1 "cut short"
[ "$fail" = 0 ] && echo "memory-test: $cases cases ok"
exit "$fail"
