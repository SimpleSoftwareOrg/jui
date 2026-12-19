#!/usr/bin/env bash
# tools/records/fuzz.sh OUT [SECONDS] [WORKERS]: the long local fuzz campaign of the records, the protocol and the message fold
# (docs/records.md, "Fuzzing"). Builds every c_fuzz binary of records/, protocol/ and conformance/ in toolchains//:linux_fuzz (ASan +
# UBSan, as the gate builds them), then fuzzes all of them at once for SECONDS each (default 1800) in libFuzzer's fork mode with WORKERS
# processes per target (default 2). Each target starts from its committed corpus and the corpus it grew in OUT/<target>/corpus before,
# so a campaign resumes where the last one stopped. Crashes, timeouts and out-of-memory inputs go to OUT/<target>/crashes; the first
# ten are minimised into OUT/<target>/minimised. Prints runs, exec/s and crashes per target. Exit 0: no target crashed.
# BUCK2 names the Buck2 client (default gate/tools/buck2). Run from the root; OUT must not be on a small disk (fork mode writes there).
set -euo pipefail
out="$(mkdir -p "$1" && cd "$1" && pwd)" seconds="${2:-1800}" workers="${3:-2}"
buck2="${BUCK2:-gate/tools/buck2}"
config=(--config-file .github/ci/local.buckconfig --console none --show-full-output)
targets=(records:records_fuzz protocol:protocol_fuzz conformance:fold_fuzz)
mkdir -p "$out/bin" "$out/tmp"
binaries=()
for target in "${targets[@]}"; do binaries+=("//${target}__bin"); done
"$buck2" build "${config[@]}" --target-platforms toolchains//:linux_fuzz "${binaries[@]}" > "$out/bin/listing"
"$buck2" build "${config[@]}" --target-platforms prelude//platforms:default toolchains//:llvm > "$out/bin/llvm"
for target in "${targets[@]}"; do
  cp "$(awk -v label="jui//${target}__bin" '$1 == label { print $2 }' "$out/bin/listing")" "$out/bin/${target#*:}"
done
export TMPDIR="$out/tmp"
export ASAN_SYMBOLIZER_PATH="$(awk '{ print $2 }' "$out/bin/llvm")/bin/llvm-symbolizer"
export ASAN_OPTIONS="halt_on_error=1:abort_on_error=0:detect_leaks=1:detect_stack_use_after_return=1:symbolize=1"
export UBSAN_OPTIONS="halt_on_error=1:abort_on_error=0:print_stacktrace=1:symbolize=1"
fuzz() { # fuzz PACKAGE NAME
  local dir="$out/$2"
  mkdir -p "$dir/corpus" "$dir/crashes" "$dir/minimised"
  "$out/bin/$2" -fork="$workers" -ignore_crashes=1 -ignore_timeouts=1 -ignore_ooms=1 -max_total_time="$seconds" -max_len=16384 \
    -rss_limit_mb=2048 -timeout=10 -artifact_prefix="$dir/crashes/" "$dir/corpus" "$1/tests/corpus" > "$dir/log" 2>&1 || true
}
for target in "${targets[@]}"; do fuzz "${target%%:*}" "${target#*:}" & done
wait
code=0
for target in "${targets[@]}"; do
  name="${target#*:}" dir="$out/${target#*:}"
  mapfile -t found < <(find "$dir/crashes" -type f | sort)
  for crash in "${found[@]:0:10}"; do
    "$out/bin/$name" -minimize_crash=1 -runs=20000 -exact_artifact_path="$dir/minimised/$(basename "$crash")" "$crash" > /dev/null 2>&1 || true
  done
  last="$(grep -E '^#[0-9]+: cov:' "$dir/log" | tail -n 1 || true)"
  runs="$(sed -E 's/^#([0-9]+):.*/\1/' <<< "${last:-#0: time: 0s}")" spent="$(sed -E 's/.* time: ([0-9]+)s.*/\1/' <<< "${last:-#0: time: 0s}")"
  echo "$name: $runs runs in $spent s, $((runs / (spent > 0 ? spent : 1))) exec/s, crashes ${#found[@]}, corpus $(find "$dir/corpus" -type f | wc -l)"
  [ "${#found[@]}" = 0 ] || code=1
done
exit "$code"
