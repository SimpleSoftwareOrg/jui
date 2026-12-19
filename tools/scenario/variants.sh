#!/usr/bin/env bash
# tools/scenario/variants.sh [SCENARIO.jsonl ...]: the metamorphic relations of docs/scenarios.md (Variants) on the ant-light entry:
# each scenario runs in several variants (frame cadence, density) that must agree, and every variant keeps the invariants.
#   RUNNER     the runner binary (default: built here with Buck2 for linux_release)
#   OUT        where the variants' results go (default: buck-out/variants)
#   RELATIONS  a comma-separated subset (default: every relation)
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
runner="${RUNNER:-}"
if [ -z "$runner" ]; then
  runner="$("${BUCK2:-gate/tools/buck2}" build --config-file .github/ci/local.buckconfig --show-full-output \
    --target-platforms toolchains//:linux_release //tools/scenario:runner 2> /dev/null | awk '{print $2}')"
fi
[ -x "$runner" ] || { echo "run.sh: no runner binary" >&2; exit 2; }
out="${OUT:-$root/buck-out/variants}"
mkdir -p "$out"
exec node "$root/tools/scenario/js/variants.mjs" "$root" "$runner" "$out" "$@"
