#!/usr/bin/env bash
# .github/ci/gate.sh: the gate's verdict that a hosted runner can give, on every C directory JUI grades (graded.sh):
#   1. the gate's programs, built by native/tools/cc_build.sh with the runner's cc, as Simple's CI builds them for its debt check;
#   2. the gate's pinned clang 19.1.7 and sysroot (toolchains//:llvm, toolchains//:sysroot), through Buck2 and their sha256;
#   3. gate/tools/debt.sh (docs/debt.md): the structure gate, the gate's own limits and rules, with no baseline: every finding fails but those that
#      only report (tools/report_only/debt.sh).
# The checks of a full `rigor grade` (symbols and the deny list, layering, mutants, witness) need JUI registered in the gate (products/jui).
# Run from the root after setup.sh. Exit 0: no finding; 1: findings; 2: the tools could not run.
set -euo pipefail
programs="$RUNNER_TEMP/gate-programs"
(cd gate && CC="${CC:-cc}" JOBS="$(nproc)" native/tools/cc_build.sh release "$programs" > /dev/null)
"$BUCK2" build --config-file .github/ci/local.buckconfig --console simple --target-platforms prelude//platforms:default --show-full-output \
  toolchains//:llvm toolchains//:sysroot > "$RUNNER_TEMP/trees"
tree() { awk -v label="toolchains//:$1" '$1 == label { print $2 }' "$RUNNER_TEMP/trees"; }
mapfile -t graded < <(.github/ci/graded.sh)
echo "gate: structure of ${graded[*]}"
findings=() # every finding with its line, for the record of the run (gate-record), when the pinned gate can write them
grep -q -e '--findings)' gate/tools/debt.sh && findings=(--findings "$RUNNER_TEMP/gate-findings.jsonl")
RIGOR_GATE_DIR="$PWD/gate" RIGOR_PROGRAMS="$programs" RIGOR_CLANG="$(tree llvm)/bin/clang-19" RIGOR_SYSROOT="$(tree sysroot)" \
  tools/report_only/debt.sh --cell jui --policy .github/ci/policy.toml --jobs "$(nproc)" "${findings[@]}" "${graded[@]}"
echo "gate: no finding"
