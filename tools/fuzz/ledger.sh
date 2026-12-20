#!/usr/bin/env bash
# tools/fuzz/ledger.sh LEDGER: the campaign's progress toward #77's "24 h without findings" for one target. LEDGER is campaign.sh's
# ledger.tsv (date, commit, seconds, jobs, runs, corpus units, findings per night). A night counts seconds x jobs fuzzing hours (one
# libFuzzer process per job, one per processor); a night with a finding sets the clean count back to zero. Prints one line:
# nights, all hours, clean hours since the last finding, clean runs, and whether the 24 h goal is reached. Exit 0.
set -euo pipefail
awk -F '\t' -v goal="${FUZZ_GOAL_HOURS:-24}" '
  { nights++; hours += $3 * $4 / 3600; if ($7 > 0) { clean = 0; clean_runs = 0 } else { clean += $3 * $4 / 3600; clean_runs += $5 } }
  END {
    printf "ledger: %d nights, %.2f h fuzzed, %.2f h and %d runs clean since the last finding, goal %d h: %s\n",
      nights, hours, clean, clean_runs, goal, clean >= goal ? "reached" : "not yet"
  }' "$1"
