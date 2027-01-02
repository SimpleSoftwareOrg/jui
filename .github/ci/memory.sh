#!/usr/bin/env bash
# .github/ci/memory.sh LISTING OUT [LIST]: judges the memory job (build.sh memory): the results that LISTING names (results.sh, whose words go to OUT), where
# a test that ran out of its time is no finding when LIST (memory-left.txt) names it. Any other end of it is, and so is a result that is not
# whole, or a row of LIST whose test did not run at all.
# Exit 0: every test passed or is forgiven; 1: some are not, one per line.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
listing="$1" out="$2" list="${3:-$here/memory-left.txt}" status=0
"${RESULTS:-$here/results.sh}" "$listing" > "$out" || status=$?
cat "$out"
while read -r target test _; do # the results file of each row, and the test in it
  path="$(awk -v target="$target" '$1 == target { print $2 }' "$listing")"
  [ -n "$path" ] && [ -f "$path" ] && jq -e -s --arg test "$test" 'any(.[]; .id == $test)' "$path" > /dev/null 2>&1 || echo "gone $target $test"
done < <(grep -v -E '^(#|$)' "$list" || [ $? = 1 ]) > "$out.gone"
awk -v status="$status" '
  FILENAME == ARGV[1] { if ($0 !~ /^(#|$)/) slow["  " $1 " " $2 ": fail timeout after "] = 1; next }
  FILENAME == ARGV[2] { print "FAIL  " $2 " " $3 ": memory-left.txt names it, and no such test ran: take the row out"; bad = 1; next }
  { last = $0 }
  !/^  / { next }
  { found++; end = index($0, "timeout after "); if (end && substr($0, 1, end + 13) in slow) { print "left out, too slow here:" $0; next }
    print "FAIL" $0; bad = 1 }
  END {
    if (last !~ /^result files [0-9]+, tests [0-9]+, passed [0-9]+$/) { print "FAIL  results.sh did not come to its end (exit " status ")"; bad = 1 }
    else if (status != 0 && !found) { print "FAIL  results.sh ended with " status " and names no test"; bad = 1 }
    exit bad
  }' "$list" "$out.gone" "$out"
