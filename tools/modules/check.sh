#!/usr/bin/env bash
# tools/modules/check.sh [ROOT [LIST]]: no module grows past 2,000 lines of code. A module is a folder with a BUCK file; its lines are those of its .c and .h
# files that are not blank, without tests/ and without modules below it (gate/docs/scopes.md, `module-too-large`, asks the same of a product with a
# scope file). LIST (sizes.tsv) names the modules that were larger on 2 January 2027, each with the most lines it may have. Over that number is red, and
# so is a number more than 500 above the module, or a line for a module that is small enough: the list only gets shorter.
# Exit 0: every module fits; 1: some do not, one per line; 2: the check could not run.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
list="$(realpath -e -- "${2:-$here/sizes.tsv}")" || exit 2
cd "${1:-$here/../..}" || exit 2
mapfile -t files < <(git ls-files -co --exclude-standard -- '*BUCK' '*.c' '*.h' ':!gate' ':!prototypes' ':!spikes' ':!third_party' | grep -v -e '/tests/' -e '^tests/')
[ "${#files[@]}" -gt 0 ] || { echo "modules: no file" >&2; exit 2; }
kept=()
for file in "${files[@]}"; do [ ! -f "$file" ] || kept+=("$file"); done
${AWK:-awk} -F'\t' -v limit=2000 -v slack=500 '
  function module_of(path) {
    while (sub(/\/[^\/]*$/, "", path)) if (path in module) return path
    return ""
  }
  BEGIN {
    for (i = 2; i < ARGC; i++) if (ARGV[i] ~ /(^|\/)BUCK$/) { path = ARGV[i]; ARGV[i] = ""; if (sub(/\/BUCK$/, "", path)) module[path] = 1 }
  }
  FILENAME == ARGV[1] {
    if ($0 ~ /^(#|$)/) next
    if (NF != 2 || $2 !~ /^[1-9][0-9]*$/ || $1 in most) { print "sizes.tsv:" FNR ": not a module, a tab and a number, or there twice"; bad = 1; next }
    most[$1] = $2
    next
  }
  FNR == 1 { at = module_of(FILENAME) }
  at != "" && /[^ \t\r]/ { lines[at]++ }
  END {
    for (name in lines) {
      size = lines[name]; total++
      if (!(name in most)) { if (size > limit) { print name ": " size " lines of code, the most is " limit ": split it by subject"; bad = 1 } }
      else if (size > most[name]) { print name ": " size " lines of code, the most for it is " most[name] ": move a part of it into a module of its own"; bad = 1 }
      else if (size <= limit) { print name ": " size " lines of code are few enough: take its line out of sizes.tsv"; bad = 1 }
      else if (most[name] - size > slack) { print name ": " size " lines of code: lower its number in sizes.tsv to " size + slack " or less"; bad = 1 }
    }
    for (name in most) if (!(name in lines)) { print name ": sizes.tsv names it, and there is no such module"; bad = 1 }
    if (!bad) print "modules: " total " modules fit"
    exit bad
  }' "$list" "${kept[@]}"
