#!/usr/bin/env bash
# .github/ci/graded.sh: the directories whose C the gate's structure check grades, one per line: every top-level directory with a BUCK file
# in it or below, but the gate itself, platform (c_wasm and c_android_so glue, which gate/tools/debt.sh cannot read; a rigor grade reads it),
# prototypes and spikes (experiments, measured but not graded), third_party, tools, and fonts (only c_embed byte arrays of font chunks:
# gate/tools/debt.sh judges a c_embed's generated .c as source, so every chunk over ~8 KB is a file-length finding).
set -euo pipefail
git ls-files -co --exclude-standard -- '*/BUCK' 'BUCK' | cut -d/ -f1 | sort -u \
  | grep -vxE 'BUCK|fonts|gate|platform|prototypes|spikes|third_party|tools' || true
