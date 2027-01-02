#!/usr/bin/env bash
# .github/ci/build.sh TARGET OUT: build and test JUI for TARGET on this machine (local.buckconfig: every action here, no cache):
#   linux    every target in release, then in san (linux_release, linux_san); building a c_test's <name>_results runs the test. Then the tests that
#            declare `threads = True` under ThreadSanitizer (linux_tsan), which sees two threads that touch the same data, and two stages of the gate over
#            the facts that the release build left (tools/facts_rules/check.sh)
#   memory   every test under MemorySanitizer (linux_msan), which sees a byte that is read although nobody wrote it: the job memory of nightly.yml. A test
#            that runs out of its time there is no finding when memory-left.txt names it; any other end of it is
#   wasm32   every c_wasm module, every package window module and the package release (tools/packages) for toolchains//:wasm32_release
#   android  every target for toolchains//:android_release (c_android_so and the libraries; tests do not run there)
# Writes OUT.<platform>.listing (Buck2's --show-full-output) and OUT.<platform>.actions (its action ends) for each build; Buck2's console goes to stderr. Then checks the test results
# of the listings (results.sh). Exit status: that of the first build or check that failed.
set -uo pipefail
target="$1" out="$2"
buck2="${BUCK2:-gate/tools/buck2}"
flags=(--config-file .github/ci/local.buckconfig --console simple --show-full-output)
here="$(cd "$(dirname "$0")" && pwd)"
code=0
build() { # build PLATFORM PATTERN...
  local platform="$1" start=$SECONDS
  shift
  "$buck2" build "${flags[@]}" --target-platforms "toolchains//:$platform" "$@" > "$out.$platform.listing" || { status=$?; [ "$code" != 0 ] || code=$status; }
  "$buck2" log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' > "$out.$platform.actions" || true # for the record of the run (gate-record)
  echo "build $platform: exit $code in $((SECONDS - start)) s, $(wc -l < "$out.$platform.listing") outputs" >&2
}
case "$target" in
  linux)
    extra_text="$("$here/../../tools/facts_rules/check.sh" --extra)" || exit $?
    [ -n "$extra_text" ] || { echo "build: no extra targets from facts_rules" >&2; exit 1; }
    mapfile -t extra <<< "$extra_text"
    build linux_release //... "${extra[@]}"
    build linux_san //...
    mapfile -t threaded < <("$buck2" uquery --config-file .github/ci/local.buckconfig 'attrfilter(threads, True, kind("^ctest_results$", //...))' 2> /dev/null)
    [ "${#threaded[@]}" -gt 0 ] || { echo "build: no test declares threads" >&2; exit 1; }
    build linux_tsan "${threaded[@]}"
    if [ "$code" = 0 ]; then # both, so that a finding does not hide a failed test
      "$here/../../tools/facts_rules/check.sh" "$out.linux_release.listing" "$out.facts_rules" || code=$?
      "$here/results.sh" "$out".linux_*.listing || { status=$?; [ "$code" != 0 ] || code=$status; }
    fi
    ;;
  memory)
    build linux_msan //...
    "$here/results.sh" "$out.linux_msan.listing" > "$out.results" && status=0 || status=$?
    cat "$out.results"
    # what is not good, without the tests of the list that only ran out of time
    awk 'FILENAME == ARGV[1] { if ($0 !~ /^(#|$)/) slow["  " $1 " " $2 ": fail timeout after "] = 1; next }
      !/^  / { next }
      { end = index($0, "timeout after "); if (end && substr($0, 1, end + 13) in slow) { print "left out, too slow here:" $0; next }
        print "FAIL" $0; bad = 1 }
      END { exit bad }' "$here/memory-left.txt" "$out.results" || { [ "$code" != 0 ] || code=1; }
    [ "$status" = 0 ] || grep -q '^  ' "$out.results" || { [ "$code" != 0 ] || code=$status; }
    ;;
  wasm32)
    mapfile -t modules < <("$buck2" uquery --config-file .github/ci/local.buckconfig 'kind("^(wasm_module|window_module|package_release)$", //...)' 2> /dev/null)
    [ "${#modules[@]}" -gt 0 ] || { echo "build: no c_wasm module" >&2; exit 1; }
    build wasm32_release "${modules[@]}"
    ;;
  android)
    build android_release //...
    ;;
  *) echo "build: unknown target $target" >&2; exit 2 ;;
esac
exit "$code"
