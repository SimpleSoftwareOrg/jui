#!/usr/bin/env bash
# .github/ci/mutants.sh OUT [MODULE]: breaks one library of the folders in mutants.txt on purpose, one place at a time, runs its tests on each, and writes the
# changes that no test noticed to the summary of the run (gate/docs/mutants-list.md). The list is for a reader and never red. Without MODULE (//pkg:name@2) it is
# the turn of the day. Writes OUT.targets, OUT.listing, OUT.err and OUT.md. Exit 1: the list could not be made.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
out="$1" buck2="${BUCK2:-gate/tools/buck2}" tool="$here/../../gate/tools/mutants.sh"
fail() { echo "mutants: $1" >&2; [ ! -s "$out.err" ] || tail -n 20 "$out.err" >&2; exit 1; }
"$buck2" uquery --config-file .github/ci/local.buckconfig --json --output-attribute '^(buck.type|srcs|deps|exported_deps)$' \
  "kind('^(cxx_library|cxx_test)\$', //...)" > "$out.targets" 2> "$out.err" || fail "Buck2 could not name the libraries"
module="${2:-$("$tool" choose "$here/mutants.txt" "$out.targets" "$(($(date +%s) / 86400))")}" || fail "no library is next"
echo "mutants: $module (again: .github/ci/mutants.sh OUT $module)"
trap 'rm -rf -- grade/jui' EXIT
target="$("$tool" plan . "$out.targets" "$module")" || fail "no plan for $module"
judge="$("$here/../../tools/facts_rules/check.sh" --extra | tail -n 1)" && [ -n "$judge" ] || fail "check.sh names no judge"
"$buck2" build --config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple \
  -c rigor.grade_root=jui//grade -c rigor.mutants_list=1 --show-full-output "$target" "$judge" > "$out.listing" 2> "$out.err" || fail "the changes of $module did not build"
report="$(awk -v target="$target" '$1 == target && /report[.]json$/ { print $2 }' "$out.listing")"
rigor="$(awk -v target="$judge" '$1 == target { print $2 }' "$out.listing")"
[ -f "$report" ] || fail "no report of $module"
"$tool" report "$rigor/rigor" "$module" "$report" grade/jui/gate-mutants/left.txt > "$out.md" || fail "no list of $module"
[ -s "$out.md" ] || fail "an empty list of $module"
head -n 3 "$out.md"
[ -z "${GITHUB_STEP_SUMMARY:-}" ] || cat "$out.md" >> "$GITHUB_STEP_SUMMARY"
