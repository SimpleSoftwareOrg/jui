#!/usr/bin/env bash
# .github/ci/graded.sh: the directories whose C the gate's structure check grades, one per line: every top-level directory with a BUCK file
# in it or below, but the gate itself, catalogs (JSON catalogs and the build of their web packages; tools/packages/check.sh fails on any C there), platform (c_wasm and c_android_so glue, which gate/tools/debt.sh cannot read; a rigor grade reads it),
# prototypes and spikes (experiments, measured but not graded), third_party and tools.
set -euo pipefail
git ls-files -co --exclude-standard -- '*/BUCK' 'BUCK' | cut -d/ -f1 | sort -u \
  | grep -vxE 'BUCK|catalogs|gate|platform|prototypes|spikes|third_party|tools' || true
