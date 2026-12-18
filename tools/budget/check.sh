#!/usr/bin/env bash
# tools/budget/check.sh RECORD BUDGETS [PREVIOUS]: every number of RECORD (a ledger record, record.sh) against its budget in BUDGETS
# (budgets.json), and, with PREVIOUS (an earlier record), the change since it. Prints a Markdown table, one row per number of every target.
# A number with a budget passes at or below it. A budget is raised only by changing BUDGETS in the same pull request, where the diff shows it.
# Exit 0: every number within its budget; 1: some number over it (each one named on stderr), a target of BUDGETS missing from RECORD,
# or a budgeted number missing.
set -euo pipefail
record="$1" budgets="$2" previous="${3:-}"
[ -n "$previous" ] && [ -f "$previous" ] || previous=/dev/null
jq -r -n --slurpfile record "$record" --slurpfile budgets "$budgets" --rawfile previous "$previous" '
  ($record[0].targets) as $measured
  | (try ($previous | fromjson | .targets) catch {}) as $before
  | ["| target | number | value | budget | change | verdict |", "|---|---|---|---|---|---|"][],
    ($budgets[0].targets | to_entries[] | .key as $target | .value.budgets as $limits
      | ($measured[$target] // {}) as $numbers
      | ($numbers | to_entries | map(select(.value | type == "number")) | map(.key)) as $names
      | (($names + ($limits | keys)) | unique)[] as $name
      | $numbers[$name] as $value
      | $limits[$name] as $limit
      | ($before[$target][$name]) as $old
      | (if $value == null then "MISSING" elif $limit == null then "-" elif $value <= $limit then "ok" else "OVER" end) as $verdict
      | "| \($target) | \($name) | \($value // "-") | \($limit // "-") | \(if $old == null or $value == null then "-" else (($value - $old) | tostring) end) | \($verdict) |")'
failures="$(jq -r -n --slurpfile record "$record" --slurpfile budgets "$budgets" '
  ($record[0].targets) as $measured
  | $budgets[0].targets | to_entries[] | .key as $target
  | if ($measured[$target] == null) then "\($target): not measured"
    else .value.budgets | to_entries[] | .key as $name | .value as $limit | $measured[$target][$name] as $value
      | if $value == null then "\($target) \($name): not measured"
        elif $value > $limit then "\($target) \($name): \($value) is over the budget \($limit)"
        else empty end
    end')"
[ -z "$failures" ] || { printf 'budget: %s\n' "$failures" >&2; echo "budget: shrink it, or raise the budget in budgets.json in this pull request" >&2; exit 1; }
