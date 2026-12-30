#!/usr/bin/env bash
# .github/factory/conformance.sh [COMMIT]: what the hosted job `conformance` judges, after a change since COMMIT (default HEAD) in C, a BUCK file, the
# protocol, its catalogs or the suites: the tables made from the catalogs (tools/catalog/tests/gen_test.sh) and the A2UI suites (conformance/run.sh), held
# to conformance/baseline.txt and to that of COMMIT. The suites run in a copy, buck-out/conformance/tree, with a build server of its own: they write a
# file into the tree, and build with a setting that the other builds do not have.
# It needs the files of a2ui at the commit of conformance/a2ui.version in a folder a2ui-<that commit>, and looks for it in FACTORY_A2UI, else in
# gate/toolchains/prefetched/jui-tools. Without them it says that it did not run, and ends with 0. PYTHON is a python3 with PyYAML.
# Exit 0: all holds, or nothing to judge, or not run; 1: a case or a table is red, or they do not build.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
root="$PWD" place="$PWD/buck-out/conformance" tree="$PWD/buck-out/conformance/tree"
stop() { echo "conformance: RED: $*"; exit 1; }
base="$(git rev-parse -q --verify "${1:-HEAD}^{commit}")" || stop "${1:-HEAD} is no commit"
changed="$(git diff --no-renames --name-only "$base" && git ls-files -o --exclude-standard)" || stop "git does not say what changed"
grep -qE '\.[ch]$|(^|/)BUCK$|^(protocol|records|conformance|catalogs|packages|tools/(catalog|packages|agent_index))/|^(\.buckconfig|\.github/ci/local\.buckconfig|gate)$' <<< "$changed" || { echo "conformance: nothing to judge"; exit 0; }
a2ui="$(realpath -m "${FACTORY_A2UI:-gate/toolchains/prefetched/jui-tools}")/a2ui-$(tr -d '[:space:]' < conformance/a2ui.version)"
if [ ! -d "$a2ui/conformance" ]; then
  echo "there is no ${a2ui##*/}"
  echo "conformance: NOT run here, GitHub runs it"
  exit 0
fi
# with a HOME of its own the copy has its own build server, and `kill` ends no other (counts.sh)
end_daemon() { [ ! -d "$tree/buck-out/v2" ] || (cd "$tree" && HOME="$place/home" timeout -k 5 30 "${BUCK2:-gate/tools/buck2}" kill) > /dev/null 2>&1; }
trap end_daemon EXIT
trap 'exit 1' TERM INT HUP
# the build output of an earlier copy stays: Buck2 looks at the content of the files
mkdir -p "$tree" && find "$tree" -mindepth 1 -maxdepth 1 ! -name buck-out -exec rm -rf {} + &&
  tar -c --anchored --exclude=./buck-out --exclude=./cache --exclude=./.buck2-client --exclude=./.git --exclude=./gate/.git --exclude=./gate/toolchains/prefetched . | tar -x -p -C "$tree" ||
  stop "no copy of the tree (is the disk full?)"
[ ! -d gate/toolchains/prefetched ] || cp -rs "$root/gate/toolchains/prefetched" "$tree/gate/toolchains/" || stop "no copy of the tree"
red=()
tools/catalog/tests/gen_test.sh "$a2ui" || red+=(tools/catalog/tests/gen_test.sh)
previous=()
git show "$base:conformance/baseline.txt" > "$place/previous.txt" 2> /dev/null && previous=("$place/previous.txt")
(cd "$tree" && HOME="$place/home" conformance/run.sh "$a2ui" "${previous[@]}") > "$place/said" 2>&1 || red+=(conformance/run.sh)
if [ "${#red[@]}" -gt 0 ]; then
  grep -aE 'error:|Error: |^Action failed: ' "$place/said" | head -n 5
  grep -aE 'NEW FAILURE|baseline' "$place/said" | head -n 12
  stop "$(printf '%s\n' "${red[@]}" | paste -sd ' '), see the lines above and buck-out/conformance/said"
fi
echo "conformance: $(sed -nE 's/^\| \*\*total\*\* \| ([0-9]+) .*/\1/p' "$place/said") cases pass, the baseline holds"
