#!/usr/bin/env bash
# conformance/run.sh A2UI_DIR [PREVIOUS_BASELINE]: the A2UI conformance suites of the a2ui checkout at A2UI_DIR against //protocol:protocol.
#   1. conformance/tools/gen_cases.py turns the suites, then JUI's own conformance/jui/*.yaml, into conformance/generated/cases.c
#      (git-ignored; no a2ui content is committed);
#   2. Buck2 builds //conformance:conformance, defined only with -c jui.conformance=1;
#   3. the runner feeds each case to the protocol as JSONL, folds its records into the reference model and judges errors and state;
#      it prints every failure, a per-suite table (pass, fail, not implemented, other: version or not applicable) and holds the shrink-only
#      baseline conformance/baseline.txt: a failure not in it fails, an entry that passes now fails (remove it), and with
#      PREVIOUS_BASELINE (the baseline of the pull request's base) an entry that is not in the previous one fails.
# PYTHON names a python3 with PyYAML (default python3), BUCK2 the Buck2 client (default gate/tools/buck2). Exit 0: the baseline holds.
set -euo pipefail
a2ui="$1"
previous="${2:-}"
cd "$(dirname "$0")/.."
"${PYTHON:-python3}" -I conformance/tools/gen_cases.py "$a2ui" conformance/generated/cases.c
listing="$("${BUCK2:-gate/tools/buck2}" build --config-file .github/ci/local.buckconfig -c jui.conformance=1 --console simple \
  --show-full-output //conformance:conformance)"
binary="$(awk '$1 ~ /\/\/conformance:conformance$/ { print $2 }' <<< "$listing")"
[ -x "$binary" ] || { echo "run: no runner binary in the build listing" >&2; exit 2; }
arguments=(--baseline conformance/baseline.txt --verbose)
[ -z "$previous" ] || arguments+=(--previous-baseline "$previous")
"$binary" "${arguments[@]}"
