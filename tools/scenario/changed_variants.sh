#!/usr/bin/env bash
# tools/scenario/changed_variants.sh RANGE...: every relation of variants.sh, so also deviceScale, theme and coalescing, which otherwise
# run only at night, on the scenario files that `git diff RANGE` adds or changes. All relations together also report an excuse in such a
# file that nothing needs any more. RUNNER, OUT as in variants.sh. No such file: says so and exits 0.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
list="$(git diff --name-only --diff-filter=AMR "$@" -- 'scenarios/*.jsonl')"
[ -n "$list" ] || { echo "changed_variants: judged 0, no scenario added or changed"; exit 0; }
mapfile -t files <<< "$list"
unset RELATIONS
OUT="${OUT:-$root/buck-out/variants_changed}" exec tools/scenario/variants.sh "${files[@]}"
