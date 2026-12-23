#!/usr/bin/env bash
# tools/scenario/run.sh [SCENARIO.jsonl ...]: runs the A2UI scenarios (docs/scenarios.md) natively: compiles each one to records,
# drives the render core with the runner binary once per theme of theme/matrix.json, and checks its expectations and goldens.
#   RUNNER   the runner binary (default: built here with Buck2 for linux_release)
#   OUT      where results, actual and diff images go (default: buck-out/scenarios)
#   UPDATE=1 writes the goldens instead of comparing them; TOLERANCE: the largest channel difference an image may have (default 0)
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
runner="${RUNNER:-}"
if [ -z "$runner" ]; then
  runner="$("${BUCK2:-gate/tools/buck2}" build --config-file .github/ci/local.buckconfig --show-full-output \
    --target-platforms toolchains//:linux_release //tools/scenario:runner 2> /dev/null | awk '{print $2}')"
fi
[ -x "$runner" ] || { echo "run.sh: no runner binary" >&2; exit 2; }
out="${OUT:-$root/buck-out/scenarios}"
mkdir -p "$out"
# A picture that is a byte copy of another says nothing of its own: named, not failed. Before the run, whose last line is its summary.
find scenarios -path '*/goldens/*.png' | sort | xargs md5sum | awk 'seen[$1] { print "note: " $2 " is a byte copy of " seen[$1]; next } { seen[$1] = $2 }'
exec node "$root/tools/scenario/js/run.mjs" "$root" "$runner" "$out" "$@"
