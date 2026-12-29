#!/usr/bin/env bash
# tools/report_only/debt.sh [ARGUMENT]...: gate/tools/debt.sh with these arguments, run from the root. Its report comes first, then once more the
# findings that only report (list.awk). Exit 0: no finding, or none but those; 1: findings that fail; 2: the tools could not run.
set -euo pipefail
code=0
report="$(bash gate/tools/debt.sh "$@")" || code=$?
[ -z "$report" ] || printf '%s\n' "$report"
[ "$code" = 1 ] || exit "$code"
awk="${AWK:-awk}"
printf '%s\n' "$report" | "$awk" -f tools/report_only/list.awk -f tools/report_only/split.awk || exit "$?"
echo "report_only: every finding here only reports (tools/report_only.tsv), leave them"
