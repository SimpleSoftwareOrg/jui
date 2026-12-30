#!/usr/bin/env bash
# tools/style/check.sh [DIRECTORY...]: the house rules (style.awk) on every C file that git knows, or could add, under the DIRECTORYs
# (default: every directory of the repository but gate, prototypes, spikes and third_party, and the faults on purpose). Exit 0: no problem; 1: some, one per line.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
cd "$(git -C "$here" rev-parse --show-toplevel)"
if [ "$#" -eq 0 ]; then
  set -- . ':!gate' ':!prototypes' ':!spikes' ':!third_party' ':!tools/style/tests/cases' ':!tools/facts_rules/plants'
fi
mapfile -d '' files < <(git ls-files -z -co --exclude-standard -- "$@" | grep -zE '\.[ch]$' || true)
if [ "${#files[@]}" -eq 0 ]; then
  echo "style: no C file"
  exit 0
fi
${AWK:-awk} -f "$here/style.awk" "${files[@]}"
echo "style: ${#files[@]} C files keep the house rules"
