#!/usr/bin/env bash
# .github/ci/mutants-test.sh: mutants.sh with a Buck2, a tool of the gate, a judge and a date that are made up.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/.github/ci" "$work/gate/tools" "$work/tools/facts_rules" "$work/bin"
cp "$here/mutants.sh" "$here/mutants.txt" "$work/.github/ci/"
program() { { echo '#!/usr/bin/env bash'; cat; } > "$work/$1"; chmod +x "$work/$1"; } # program PATH: a script from what stands on the input
program bin/date <<< 'echo 864000'
program tools/facts_rules/check.sh <<< 'echo first; echo "${JUDGE-gate//toolchains:judge}"'
program gate/tools/mutants.sh <<'END'
echo "$*" >> "$WORK/calls"
case "$1" in
  choose) [ -z "${NO_TURN:-}" ] || exit 2; echo //a:a ;;
  plan) [ -z "${NO_PLAN:-}" ] || exit 2; mkdir -p grade/jui; echo jui//grade/jui/gate-mutants:mutants ;;
  report) [ -z "${NO_LIST:-}" ] || exit 2; [ -n "${EMPTY:-}" ] || printf '### %s: 3 changes\n' "$3" ;;
esac
END
program buck2 <<'END'
if [ "$1" = uquery ]; then [ -z "${NO_TARGETS:-}" ] || exit 3; echo '{}'; exit; fi
[ -z "${NO_BUILD:-}" ] || exit 3
[ -d grade/jui ] && [[ "$*" == *" -c rigor.grade_root=jui//grade -c rigor.mutants_list=1 "* ]] || { echo "not what c_mutants needs: $*" >&2; exit 9; }
echo "gate//toolchains:judge $WORK/judge"
[ -n "${NO_REPORT:-}" ] || { echo '{}' > "$WORK/report.json"; echo "jui//grade/jui/gate-mutants:mutants $WORK/report.json"; }
END
fail=0 cases=0
expect() { # expect WHAT CODE WORDS [NAME=VALUE | MODULE]...: one run, and no grade folder is left
  local what="$1" want="$2" words="$3" code=0 said settings=() module=()
  shift 3
  for word in "$@"; do case "$word" in *=*) settings+=("$word") ;; *) module+=("$word") ;; esac; done
  cases=$((cases + 1))
  rm -f "$work/calls" "$work/report.json"
  said="$(cd "$work" && env -u GITHUB_STEP_SUMMARY WORK="$work" PATH="$work/bin:$PATH" BUCK2=./buck2 "${settings[@]}" .github/ci/mutants.sh "$work/out" "${module[@]}" 2>&1)" || code=$?
  if [ "$code" != "$want" ] || [[ "$said" != *"$words"* ]] || [ -e "$work/grade/jui" ]; then echo "mutants-test: $what: exit $code, $said"; fail=1; fi
}
called() { # called WHAT WORDS: the tool of the gate got these words in the last run
  cases=$((cases + 1))
  grep -qF -- "$2" "$work/calls" || { echo "mutants-test: $1: the tool was called with $(cat "$work/calls")"; fail=1; }
}
expect "a list" 0 "### //a:a: 3 changes"
called "the number of the day takes the turn" "choose $work/.github/ci/mutants.txt $work/out.targets 10"
called "the judge and the report" "report $work/judge/rigor //a:a $work/report.json grade/jui/gate-mutants/left.txt"
expect "a library by name" 0 "### //b:b: 3 changes" //b:b
expect "the summary of the run" 0 "3 changes" "GITHUB_STEP_SUMMARY=$work/summary"
cases=$((cases + 1)); grep -q '### //a:a' "$work/summary" || { echo "mutants-test: the summary is empty"; fail=1; }
expect "Buck2 names no target" 1 "could not name the libraries" NO_TARGETS=1
expect "no library is next" 1 "no library is next" NO_TURN=1
expect "no plan" 1 "no plan for //a:a" NO_PLAN=1
expect "no judge" 1 "names no judge" JUDGE=
expect "a build that fails" 1 "did not build" NO_BUILD=1
expect "no report" 1 "no report of //a:a" NO_REPORT=1
expect "a report that is not whole" 1 "no list of //a:a" NO_LIST=1
expect "an empty list" 1 "an empty list" EMPTY=1
[ "$fail" = 0 ] && echo "mutants-test: $cases cases ok"
exit "$fail"
