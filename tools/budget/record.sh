#!/usr/bin/env bash
# tools/budget/record.sh COMMIT FRAGMENT...: one ledger record on stdout, from the fragments measure.sh wrote (one per target):
#   {"commit": COMMIT, "targets": {TARGET: {owned_ram_bytes: ..., ...}, ...}}
# A target measured twice is refused (exit 1).
set -euo pipefail
commit="$1"
shift
for fragment in "$@"; do
  jq -e '.target' "$fragment" > /dev/null || { echo "record.sh: $fragment has no target" >&2; exit 1; }
done
jq -c -n --arg commit "$commit" '[inputs] as $fragments
  | if ($fragments | map(.target) | unique | length) != ($fragments | length) then error("a target is measured twice") else . end
  | {commit: $commit, targets: ($fragments | map({key: .target, value: del(.target)}) | from_entries)}' "$@"
