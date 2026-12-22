#!/usr/bin/env bash
# tools/fuzz/campaign.sh LABEL SECONDS STATE OUT: one night of the scheduled fuzz campaign (#77) for one c_fuzz target, LABEL such as
# //protocol:protocol_fuzz. Builds the target's libFuzzer binary (<name>__bin) in toolchains//:linux_fuzz (ASan + UBSan, as the gate
# builds it), then fuzzes for SECONDS in libFuzzer's fork mode with one job per processor. STATE is kept between nights (CI restores and
# saves it in the Actions cache): STATE/corpus is the grown corpus, the first corpus directory, so new units land there; the committed
# seeds in <package>/tests/corpus are read but never written. STATE/ledger.tsv gets one line per night: date, commit, seconds fuzzed, jobs,
# runs, corpus units, findings. A crash, leak, timeout or out-of-memory input goes to OUT/findings and through tools/fuzz/triage.sh
# (reproduced, minimised, filed as an issue when FILE_ISSUES=1; the first three of a night). Prints the night and the clean fuzzing
# hours since the last finding (tools/fuzz/ledger.sh). Exit 0: no finding.
set -uo pipefail
label="$1" seconds="$2" state="$3" out="$4"
here="$(cd "$(dirname "$0")" && pwd)"
buck2="${BUCK2:-gate/tools/buck2}"
config=(--config-file .github/ci/local.buckconfig)
package="${label%%:*}" package="${package#//}" name="${label##*:}"
jobs="${FUZZ_JOBS:-$(nproc)}"
mkdir -p "$state/corpus" "$out/findings"
"$buck2" build "${config[@]}" --console none --target-platforms toolchains//:linux_fuzz --show-full-output \
  "//$package:${name}__bin" toolchains//:llvm > "$out/build.listing" 2> "$out/build.err" \
  || { tail -n 40 "$out/build.err"; exit 2; }
bin="$(awk -v t="jui//$package:${name}__bin" '$1 == t { print $2 }' "$out/build.listing")"
llvm="$(awk '$1 == "toolchains//:llvm" { print $2 }' "$out/build.listing")"
source "$here/sanitizers.sh" "$llvm/bin/llvm-symbolizer" "$out"
before="$(find "$state/corpus" -type f | wc -l)" start=$SECONDS
"$bin" -fork="$jobs" -max_total_time="$seconds" -timeout=25 -rss_limit_mb=2048 -print_final_stats=1 \
  -artifact_prefix="$out/findings/" "$state/corpus" "$package/tests/corpus" > "$out/fuzz.log" 2>&1
code=$? elapsed=$((SECONDS - start))
elapsed=$((elapsed < seconds ? elapsed : seconds))
runs="$(grep -E '^#[0-9]+: cov:' "$out/fuzz.log" | tail -n 1 | sed -E 's/^#([0-9]+):.*/\1/')"
units="$(find "$state/corpus" -type f | wc -l)"
mapfile -t findings < <(find "$out/findings" -maxdepth 1 -type f -regextype egrep -regex '.*/(crash|leak|timeout|oom)-[0-9a-f]+' | sort)
printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$(date -u +%F)" "${GITHUB_SHA:-local}" "$elapsed" "$jobs" "${runs:-0}" "$units" \
  "${#findings[@]}" >> "$state/ledger.tsv"
echo "fuzz $label: exit $code, ${runs:-0} runs in $elapsed s on $jobs jobs, corpus $before -> $units, ${#findings[@]} findings"
"$here/ledger.sh" "$state/ledger.tsv"
for finding in "${findings[@]:0:3}"; do
  "$here/triage.sh" "$bin" "$finding" "$label" "$out/triage" || code=1
done
[ "${#findings[@]}" = 0 ] || code=1
[ "$code" = 0 ] || tail -n 40 "$out/fuzz.log"
exit "$code"
