#!/usr/bin/env bash
# .github/factory/check.sh [BASE]: a part of what the hosted jobs judge beyond gate_job.sh and build.sh, picked by the files that differ from
# BASE (default HEAD), new files included:
#   - every scenario, after a change in a folder the scenarios draw with; otherwise the added and changed ones;
#   - every relation of the added and changed scenarios (tools/scenario/changed_variants.sh);
#   - the self test of the scenario tools, after a change in scenarios/, catalogs/, protocol/ or tools/scenario/;
#   - the sizes of the core and of each package whose code changed, against budgets.json.
# One line for each check with its exit status and last words, then of each red one its first FAIL lines and its end without the `ok` lines. Exit 0: all green; 1: a check is red.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
unset UPDATE TOLERANCE # it compares, it never writes a golden
jq -e .targets budgets.json > /dev/null || { echo "CHECKS RED: budgets.json cannot be read"; exit 1; }
base="${1:-HEAD}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
# an index of its own, so that new files count and the caller's index stays as it is; its entries have no times and sizes, so git reads each
# file: a copy is younger than a file of the same second and size, and git would take that file for unchanged
# A file that the clone leaves out (skip-worktree) stays left out; one that is there is read, whatever its flags say.
left_out() {
  git ls-files -z -t | sed -z -n 's/^S //p' | while IFS= read -r -d '' path; do [ -e "$path" ] || [ -L "$path" ] || printf '%s\0' "$path"; done
}
if ! git ls-files -z --stage | GIT_INDEX_FILE="$work/index" git -c core.ignoreStat=false update-index -z --index-info \
  || ! left_out | GIT_INDEX_FILE="$work/index" git -c core.ignoreStat=false update-index -z --skip-worktree --stdin; then
  echo "CHECKS RED: git's index cannot be read"
  exit 1
fi
export GIT_INDEX_FILE="$work/index"
git -c core.ignoreStat=false add --intent-to-add . || exit 1
git -c core.quotePath=false diff -z --no-renames --name-only "$base" | tr '\n\0' '?\n' > "$work/changed" || exit 1
[ -s "$work/changed" ] || { echo "CHECKS RED: no file differs from $base; give the commit your change began from"; exit 1; }
echo "$(wc -l < "$work/changed") files differ from $base ($(git rev-parse --short "$base"))"
touches() { grep -qE "^($1)" "$work/changed"; }
red=()
count=0
check() { # check NAME COMMAND...
  local name="$1" code=0
  shift
  "$@" < /dev/null > "$work/said" 2>&1 || code=$?
  count=$((count + 1))
  echo "$name: exit $code | $(tail -n 1 "$work/said" | cut -c 1-200)"
  [ "$code" = 0 ] || { red+=("$name"); { grep -a '^FAIL ' "$work/said" | head -n 10; sed '/^ok   /d' "$work/said" | tail -n 25; } | cut -c 1-300 | sed 's/^/    /'; }
}
size() { # size TARGET: measured, every number within its limit
  tools/budget/measure.sh "$1" "$work/size.json" > /dev/null || return 1
  tools/budget/early.sh "$work/size.json" || return 1
  jq --slurpfile limits budgets.json -r '. as $size | $limits[0].targets as $all | $all[$size.target].budgets
    | to_entries | map("\(.key) \($size[.key]) of \(.value)") | join(", ")' "$work/size.json"
}
core_size() { # the core as it ships is the recording one less what recording adds: that number has its own limit, under the target wasm32
  size wasm32_recording || return 1
  jq --slurpfile limits budgets.json -r '(.gz_bytes - .over_gz_bytes) as $core | $limits[0].targets.wasm32.budgets.gz_bytes as $most
    | "gz_bytes \($core) of \($most)", (if $core > $most then "over the limit\n" | halt_error(1) else empty end)' "$work/size.json"
}

drawn='core/|packages/|catalogs/|records/|theme/|render/|text/|icons/|protocol/|demo/|tools/(fonts|looks|scenario)/'
if touches "scenarios/|platform/web/js/text_input\.js|$drawn"; then
  RUNNER="$("${BUCK2:-gate/tools/buck2}" build --config-file .github/ci/local.buckconfig --show-full-output \
    --target-platforms toolchains//:linux_release //tools/scenario:runner 2> "$work/said" | awk '{ print $2 }')"
  [ -x "$RUNNER" ] || { tail -n 25 "$work/said"; echo "CHECKS RED: the scenario runner does not build"; exit 1; }
  export RUNNER
  mapfile -t scenarios < <(git diff --name-only --diff-filter=AMR "$base" -- 'scenarios/*.jsonl')
  if touches "$drawn|scenarios/.*/goldens/" || [ -n "$(git diff --no-renames --name-only --diff-filter=D "$base" -- scenarios)" ]; then
    check "all scenarios" tools/scenario/run.sh
  elif [ "${#scenarios[@]}" -gt 0 ]; then
    check "changed scenarios" tools/scenario/run.sh "${scenarios[@]}"
  fi
  check "relations of changed scenarios" tools/scenario/changed_variants.sh "$base"
  ! touches 'scenarios/|catalogs/|protocol/|tools/scenario/' || check "self test of the scenario tools" env -u GIT_INDEX_FILE tools/scenario/tests/self_test.sh
fi
! touches 'core/|catalogs/core/|records/|render/|text/|theme/|icons/|platform/web/host/' || check "size of the core" core_size
{
  sed -nE 's#^(packages|catalogs)/([^/]+)/.*#package_\2#p' "$work/changed" | grep -vxE 'package_(core|shared)'
  ! touches 'core/regex/' || echo package_regex
  ! touches 'packages/shared/' || printf 'package_%s\n' code mark track work
} | sort -u > "$work/packages"
while read -r target; do
  if jq -e --arg target "$target" '.targets | has($target)' budgets.json > /dev/null; then
    check "size of $target" size "$target"
  else
    echo "size of $target: no limit in budgets.json, not measured"
  fi
done < "$work/packages"

if [ "${#red[@]}" -gt 0 ]; then
  printf -v names '%s, ' "${red[@]}"
  echo "CHECKS RED: ${names%, }"
  exit 1
fi
echo "CHECKS GREEN: $count"
