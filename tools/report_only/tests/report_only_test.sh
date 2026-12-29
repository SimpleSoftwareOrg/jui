#!/usr/bin/env bash
# tools/report_only/tests/report_only_test.sh: a rule of tools/report_only.tsv only reports in a package of the free half; it fails in the held half, in a
# package the list does not name, with the trial off and without the list, and every other rule fails everywhere: in tools/report_only/debt.sh, with a
# stand-in for the gate's tool, and in tools/style/check.sh. Then the list of the repository itself. With every awk found of gawk, mawk and awk.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
mkdir -p "$work/tools" "$work/gate/tools" "$work"/packages/{freed,holds,other,freed/inner}/src
cp -r "$root/tools/report_only" "$root/tools/style" "$work/tools/"
cd "$work"
git init -q
for package in freed holds other freed/inner; do : > "packages/$package/BUCK"; done
printf 'cat report\nexit "$(cat code)"\n' > gate/tools/debt.sh

list() { # list STATE [RULE]...: a list with these rules
  printf 'trial\t%s\n' "$1"
  shift
  [ "$#" = 0 ] || printf 'rule\t%s\n' "$@"
  printf 'free\tpackages/freed\nheld\tpackages/holds\n'
}
all=(line-length short-name plain-integer-type side-effect-in-condition)
wants() { # wants CODE NAME COMMAND...
  local code=0 wanted="$1" name="$2"
  shift 2
  "$@" > said 2>&1 || code=$?
  [ "$code" = "$wanted" ] || { echo "FAIL $AWK: $name: exit $code, not $wanted"; sed 's/^/     /' said; failed=1; }
}
finds() { # finds RULE PACKAGE...: what the stand-in reports
  local rule="$1" package
  shift
  for package; do printf '%s\t//packages/%s:x\tpackages/%s/src/one.c:3\tone\t{}\n' "$rule" "$package" "$package"; done > report
  printf 'count\t%s\t%s findings, %s beyond the baseline\n' "$rule" "$#" "$#" >> report
  echo 1 > code
}
holds() { grep -qF "$1" said || { echo "FAIL $AWK: no '$1' in:"; sed 's/^/     /' said; failed=1; }; }

for AWK in gawk mawk awk; do
  command -v "$AWK" > /dev/null || continue
  export AWK
  list on "${all[@]}" > tools/report_only.tsv
  for rule in "${all[@]}"; do
    finds "$rule" freed
    wants 0 "$rule in the free half" tools/report_only/debt.sh
    holds "credited	$rule	//packages/freed:x	packages/freed/src/one.c:3	one	{}	reported only"
    for package in holds other freed/inner; do finds "$rule" "$package"; wants 1 "$rule in $package" tools/report_only/debt.sh; done
    finds "$rule" freed holds
    wants 1 "$rule in both halves" tools/report_only/debt.sh
  done
  for rule in function-length identifier-collision unchecked-narrowing-cast unit-not-scanned; do
    finds "$rule" freed
    wants 1 "$rule in the free half" tools/report_only/debt.sh
  done
  : > report
  wants 1 "a tool that ends with 1 and says nothing" tools/report_only/debt.sh
  echo 0 > code
  wants 0 "no finding" tools/report_only/debt.sh
  echo 2 > code
  wants 2 "a tool that could not run" tools/report_only/debt.sh

  short='static const int xy = 1;'
  style() { # style WANTED NAME PACKAGE TEXT
    rm -f packages/*/src/*.c
    printf '%s\n' "$4" > "packages/$3/src/one.c"
    wants "$1" "$2" tools/style/check.sh packages
  }
  style 0 "a short name in the free half" freed "$short"
  holds "style: 1 short names only report"
  REPORTED=1 style 0 "a short name in the free half, printed" freed "$short"
  holds "reported	short-name	packages/freed/src/one.c:1	xy"
  style 1 "a short name in the held half" holds "$short"
  style 1 "a short name in a package without a half" other "$short"
  style 1 "a comment in the free half" freed '// one'
  finds line-length freed
  for text in "$(list off "${all[@]}")" "$(list on)" ""; do
    printf '%s\n' "$text" > tools/report_only.tsv
    [ -n "$text" ] || rm tools/report_only.tsv
    wants 1 "the trial off, without rules or without a list" tools/report_only/debt.sh
    style 1 "the trial off, without rules or without a list" freed "$short"
  done
  for text in "$(list on function-length)" "$(list maybe)" "$(list on)"$'\ntrial\toff' "$(list on)"$'\nheld\tpackages/freed'; do
    printf '%s\n' "$text" > tools/report_only.tsv
    wants 2 "a list that cannot be understood" tools/report_only/debt.sh
    style 2 "a list that cannot be understood" freed "$short"
  done
  list on "${all[@]}" > tools/report_only.tsv
done

cd "$root"
awk -F'\t' '/^#/ { next } { seen[$1]++ } $1 ~ /^(free|held)$/ && $2 == "" { exit 1 }
  END { gap = seen["free"] - seen["held"]; exit !(seen["trial"] == 1 && seen["free"] > 0 && gap * gap <= 4) }' tools/report_only.tsv ||
  { echo "FAIL tools/report_only.tsv: not one trial line and two halves of one size"; failed=1; }
[ "$failed" = 1 ] || echo "report_only: the four rules only report in the free half, every other rule fails everywhere"
exit "$failed"
