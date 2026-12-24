#!/usr/bin/env bash
# tools/budget/early.sh FRAGMENT...: the numbers one job has just measured against budgets.json, so that a number over its limit is red in that
# job, one to three minutes into the run, and not only at its end in `ci green`, which judges all of them (check.sh) and main's numbers too.
# FRAGMENT: what measure.sh or platform/linux/budget.sh wrote, one or more objects a file. Exit 0: within their budgets, 1: one is over.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
jq -c '{commit: "early", targets: ([inputs] | map({key: .target, value: del(.target)}) | from_entries)}' -n "$@" > "$work/record.json"
jq -c --slurpfile record "$work/record.json" '.targets |= with_entries(select(.key as $target | $record[0].targets | has($target)))' budgets.json > "$work/budgets.json"
"$here/check.sh" "$work/record.json" "$work/budgets.json" > /dev/null
