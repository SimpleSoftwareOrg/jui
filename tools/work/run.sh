#!/usr/bin/env bash
# tools/work/run.sh STAGE OUT.json: builds the native scenario runner and counts the work of the web core on STAGE, the folder that
# platform/web/tests/run.sh leaves (JUI_WEB_STAGE_ONLY makes only that). tools/work/measure.mjs says what is counted. BUCK2 is the Buck2 command (default
# gate/tools/buck2), BUCK2_CONFIG a --config-file for it. Exit 0: OUT written, a fragment for tools/budget/record.sh.
set -euo pipefail
stage="$(realpath "$1")" out="$(realpath -m "$2")"
cd "$(dirname "$0")/../.."
listing="$("${BUCK2:-gate/tools/buck2}" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console none --show-full-output \
  --target-platforms toolchains//:linux_release //tools/scenario:runner)"
mkdir -p "$(dirname "$out")"
node tools/work/measure.mjs "$stage" "$(awk '$1 == "jui//tools/scenario:runner" { print $2 }' <<< "$listing")" "$out"
