#!/usr/bin/env bash
# site/test.sh WORK: builds the site into WORK/site (site/build.sh) and the native scenario runner, then runs site/test.mjs: the Save
# session button pressed by touch in headless Chrome on SwiftShader (#277), and the saved file turned into a scenario whose native frames
# have the session's digests (#278); and findings.html over the bundle of scenarios/found/ (#281), with Play into the scenario player.
# BUCK2 and BUCK2_CONFIG as for site/build.sh; LVP_ICD as for platform/web/tests/run.sh (a CPU Vulkan driver, never the machine's GPU);
# SAVE=FILE keeps the downloaded session (the fixture of tools/scenario/tests/sessions).
set -euo pipefail
work="$(mkdir -p "${1:?give a work directory}" && cd "$1" && pwd)"
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
buck2="${BUCK2:-gate/tools/buck2}"
icd="${LVP_ICD:-/usr/share/vulkan/icd.d/lvp_icd.json}"
[ -f "$icd" ] || icd=""
mkdir -p "$work/tmp"
export TMPDIR="$work/tmp"
runner="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output \
  --target-platforms toolchains//:linux_release //tools/scenario:runner 2> /dev/null | awk '{ print $2 }')"
RUNNER="$runner" site/build.sh "$work/site" > /dev/null
node --experimental-websocket site/test.mjs "$work/site" "$work/chrome-profile" "$icd" "$runner" ${SAVE:+--save "$SAVE"}
