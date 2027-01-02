#!/usr/bin/env bash
# tools/modules/tests/check_test.sh: what check.sh calls too large, in a small repository of its own.
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
git init -q "$work"
fail=0 cases=0
lines() { mkdir -p "$work/$(dirname "$1")"; awk -v many="$2" 'BEGIN { for (i = 0; i < many; i++) print "int a" i ";\n" }' > "$work/$1"; } # lines FILE MANY: as many, each with a blank one
module() { mkdir -p "$work/$1"; : > "$work/$1/BUCK"; }
expect() { # expect WHAT CODE WORDS LIST
  local code=0 said
  cases=$((cases + 1))
  printf '%b' "$4" > "$work/list"
  said="$("$here/check.sh" "$work" "$work/list" 2>&1)" || code=$?
  if [ "$code" != "$2" ] || [[ "$said" != *"$3"* ]]; then echo "check_test: $1: exit $code, $said"; fail=1; fi
}
module a; lines a/a.h 10; lines a/src/a.c 1990; lines a/tests/a_test.c 900
module a/below; lines a/below/b.c 700
expect "2,000 lines, its tests and the module below it do not count" 0 "2 modules fit" ""
lines a/a.h 11
expect "one line more" 1 "a: 2001 lines of code, the most is 2000" ""
expect "a line of the list allows it" 0 "2 modules fit" '# why\na\t2100\n'
expect "over the number of the list" 1 "the most for it is 2000" 'a\t2000\n'
expect "a number far above the module" 1 "lower its number in sizes.tsv to 2501" 'a\t2502\n'
expect "a line for a small module" 1 "a/below: 700 lines of code are few enough" 'a\t2100\na/below\t900\n'
expect "a line for no module" 1 "there is no such module" 'a\t2100\ngone\t3000\n'
expect "a line that is none" 1 "not a module, a tab and a number" 'a\t2100\na 2200\n'
expect "a module twice" 1 "there twice" 'a\t2100\na\t2200\n'
rm "$work/a/src/a.c"
git -C "$work" add -A
rm "$work/a/a.h"
expect "a file that git knows and that is gone" 0 "1 modules fit" ""
[ "$fail" = 0 ] && echo "check_test: $cases cases ok"
exit "$fail"
