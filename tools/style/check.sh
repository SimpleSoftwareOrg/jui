#!/usr/bin/env bash
# tools/style/check.sh [DIRECTORY...]: the house rules (style.awk) on every C file that git knows, or could add, under the DIRECTORYs
# (default: every directory of the repository but gate, prototypes, spikes and third_party). Exit 0: no problem; 1: some, one per line.
# A short name in a package where that rule only reports (tools/report_only/list.awk) is counted and no problem; REPORTED=1 prints each.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
cd "$(git -C "$here" rev-parse --show-toplevel)"
if [ "$#" -eq 0 ]; then
  set -- . ':!gate' ':!prototypes' ':!spikes' ':!third_party' ':!tools/style/tests/cases'
fi
mapfile -d '' files < <(git ls-files -z -co --exclude-standard -- "$@" | grep -zE '\.[ch]$' || true)
if [ "${#files[@]}" -eq 0 ]; then
  echo "style: no C file"
  exit 0
fi
${AWK:-awk} -f tools/report_only/list.awk -f "$here/style.awk" "${files[@]}"
echo "style: ${#files[@]} C files keep the house rules"
