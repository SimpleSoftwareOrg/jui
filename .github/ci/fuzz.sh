#!/usr/bin/env bash
# .github/ci/fuzz.sh OUT: run every c_fuzz target the way the gate runs it (gate/docs/fuzz.md): build its run in toolchains//:linux_fuzz
# (ASan + UBSan), which replays every corpus file of the target, then fuzzes 200,000 runs with -seed=1 (the gate's merge tier) under a
# hang guard of 600 s. Prints each target's report; for a target that crashed or stopped short, copies its reproducer to
# OUT/<target>.crash. Writes OUT/fuzz.listing (Buck2's --show-full-output). Run from the root after setup.sh. Exit 0: every target passed;
# one that the listing does not name, or whose numbers are not there, did not.
set -uo pipefail
out="$1"
buck2="${BUCK2:-gate/tools/buck2}"
config=(--config-file .github/ci/local.buckconfig)
mkdir -p "$out"
mapfile -t targets < <("$buck2" uquery "${config[@]}" 'kind("^fuzz_run$", //...)' 2> /dev/null)
[ "${#targets[@]}" -gt 0 ] || { echo "fuzz: no c_fuzz target" >&2; exit 1; }
start=$SECONDS
code=0
"$buck2" build "${config[@]}" --console simple --target-platforms toolchains//:linux_fuzz --show-full-output "${targets[@]}" \
  > "$out/fuzz.listing" 2> "$out/fuzz.err" || code=$?
echo "fuzz: built and ran ${#targets[@]} targets in $((SECONDS - start)) s, exit $code"
[ "$code" = 0 ] || { grep -E -A 12 'Action failed|BUILD FAILED|^Error' "$out/fuzz.err" | head -n 100; exit "$code"; }
declare -A named=()
while read -r label report; do
  named["${label#*//}"]=1
  dir="$(dirname "$report")" name="${label##*:}"
  verdict="$(cat "$dir/verdict")" budget="$(jq -r '.budget | numbers' "$dir/stats.json")" done_runs="$(jq -r '.runs_done | numbers' "$dir/stats.json")"
  echo "== $label: ${verdict:-no verdict}, ${done_runs:-?} of ${budget:-?} runs"
  cat "$report"
  if [ "$verdict" != pass ] || [ "${budget:-0}" -lt 1 ] || [ "${done_runs:-0}" -lt "${budget:-0}" ]; then
    code=1
    [ -s "$dir/crash" ] && cp "$dir/crash" "$out/$name.crash" && echo "fuzz: reproducer of $label in $name.crash"
  fi
done < "$out/fuzz.listing"
for target in "${targets[@]}"; do
  [ -n "${named["${target#*//}"]:-}" ] || { echo "== $target: asked for and not in the listing, so nothing says that it ran"; code=1; }
done
exit "$code"
