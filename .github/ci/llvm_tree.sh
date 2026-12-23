#!/usr/bin/env bash
# .github/ci/llvm_tree.sh: a restored gate/toolchains/prefetched/llvm.tar is trusted no more than a download. The gate's own action
# unpacks it and compares every name, mode and byte with llvm.manifest; a tar that fails is thrown away here, and the build downloads
# as it does without one. Run from the root of a checkout, after setup.sh.
set -euo pipefail
tar=gate/toolchains/prefetched/llvm.tar
[ -f "$tar" ] || { echo "llvm_tree: no restored tree, the download is taken"; exit 0; }
log="$(mktemp)"
start=$SECONDS
if "$BUCK2" build --config-file .github/ci/local.buckconfig --console none //tools/llvm:llvm > "$log" 2>&1; then
  echo "llvm_tree: the restored tree equals llvm.manifest ($((SECONDS - start)) s)"
else
  grep -E '(changed|missing|added|extra):|manifest' "$log" | head -n 10 || tail -n 20 "$log"
  echo "::warning title=llvm tree::the restored llvm.tar was not taken: thrown away, the download is taken"
  rm -f "$tar"
fi
rm -f "$log"
