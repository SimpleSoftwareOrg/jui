#!/usr/bin/env bash
# tools/ci/tests/factory_warm_test.sh: .github/factory/warm.sh builds release, then san, without a test's results, as a build that any other command
# may end; it goes on after such an end, runs once at a time, and `warm.sh end` ends it. closing.sh ends it before its parts begin and judges as
# before. Buck2 is a stand-in in a small repository. factory_check_test.sh calls it.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
cleanup() { [ ! -x "$work/repo/.github/factory/warm.sh" ] || "$work/repo/.github/factory/warm.sh" end || true; rm -rf "$work"; }
trap cleanup EXIT
mkdir -p "$work/repo/.github/factory" "$work/repo/.github/ci" "$work/repo/gate/tools"
cd "$work/repo"
cp "$root/.github/factory/warm.sh" "$root/.github/factory/closing.sh" .github/factory/
echo buck-out/ > .gitignore
git init -q . && git add -A && git -c user.name=t -c user.email=t@t commit -qm base
export SAID="$work" BUCK2=gate/tools/buck2 WARM_PAUSE=0.1
fail() { echo "factory_warm_test: $1" >&2; cat "$work/calls" buck-out/warm/log >&2; exit 1; }
cat > "$BUCK2" <<'STAND_IN'
#!/usr/bin/env bash
if [ "$1" = targets ]; then printf 'jui//core:a\njui//core:a_test\njui//core:a_test_results\n'; exit; fi
if [ "$1" = cquery ]; then # source.c belongs to a, on which nothing depends; a BUCK file half written makes the question fail
  [ ! -e half ] || exit 3
  [[ " $* " != *" source.c "* ]] || echo 'jui//core:a (toolchains//:linux_release#0123456789abcdef)'
  exit
fi
[ "$1" != build ] || paste -sd ' ' "${!##@}" >> "$SAID/built"
echo "$*" >> "$SAID/calls"
[ "$1" != clean ] || { [ ! -e "$SAID/stuck" ]; exit; }
[ ! -e "$SAID/hold" ] || { echo "$$" > "$SAID/building"; exec sleep 60; }
[ ! -e "$SAID/during" ] || { mv "$SAID/during" "$SAID/did"; . "$SAID/did"; }
[ ! -e "$SAID/busy" ] || { rm "$SAID/busy"; echo '`--exit-when=notidle` was set, and buck daemon is not idle.'; exit 4; }
[ ! -e "$SAID/preempt" ] || { rm "$SAID/preempt"; echo '`--preemptible` was set, and buck daemon preempted this command as another came in.'; exit 5; }
exit "$(cat "$SAID/code" 2> /dev/null || echo 0)"
STAND_IN
chmod +x "$BUCK2"
comes() { # comes COMMAND...: true within ten seconds
  for _ in $(seq 100); do if "$@" 2> /dev/null; then return; fi; sleep 0.1; done
  return 1
}
done_line() { [ "$(tail -n 1 buck-out/warm/log)" = "warm.sh: done" ]; }
platforms() { sed -E 's/.*toolchains\/\/:([a-z_]+) .*/\1/' "$work/calls" | paste -sd ' '; }
begin() { rm -f buck-out/warm/log; .github/factory/warm.sh > "$work/said"; } # the last line of an earlier log is no end of this one
flags() { sed -E 's/ @.*//;s/linux_(release|san)/P/' "$work/calls" | sort -u; }
touch "$work/preempt"
begin
comes done_line || fail "it does not come to its end"
[ "$(platforms)" = "linux_release linux_release linux_san" ] || fail "a build that was ended is not begun again, once"
[ "$(flags)" = "build --config-file .github/ci/local.buckconfig -j 6 --console simple --preemptible always --exit-when notidle --keep-going --skip-incompatible-targets --target-platforms toolchains//:P" ] ||
  fail "a build has other flags: $(flags)"
[ "$(paste -sd ' ' buck-out/warm/targets)" = "jui//core:a jui//core:a_test" ] || fail "it does not build all but the results of the tests"
# a red build is no reason to stop, nor to try it for ever
echo 1 > "$work/code" && : > "$work/calls"
begin
comes done_line || fail "it does not end after a red build"
[ "$(platforms)" = "linux_release linux_san" ] || fail "a red build is tried again"
# while another command is at work it waits
rm "$work/code" && touch "$work/busy" && : > "$work/calls"
begin
comes done_line || fail "it does not come to its end after another command was at work"
[ "$(platforms)" = "linux_release linux_release linux_san" ] || fail "it does not come back when Buck2 is idle again"
# a file that is changed during a build and put back: the compiler may have read the other text, and Buck2 would keep the object
during() { # during WHAT AFTER: WHAT happens in the first build, AFTER when all has ended; says what Buck2 does with all it built
  echo old > source.c && : > "$work/calls" && : > "$work/built"
  echo "$1" > "$work/during"
  begin
  comes done_line || fail "it does not come to its end after: $1"
  eval "$2"
  .github/factory/warm.sh end > "$work/said" || fail "its end is no success after: $1"
  if grep -qx clean "$work/calls"; then echo forgets; else echo keeps; fi
}
all="jui//core:a jui//core:a_test"
built() { paste -sd '|' "$work/built"; }
[ "$(during 'echo new > source.c; echo old > source.c' :)" = forgets ] || fail "a file put back during a build is not seen"
[ "$(during 'echo new > source.c' 'echo old > source.c')" = forgets ] || fail "a file put back after the build is not seen"
[ "$(during 'rm source.c' 'echo old > source.c')" = forgets ] || fail "a file that was away for a while is not seen"
[ "$(during 'echo new > source.c; touch "$SAID/preempt"' 'echo old > source.c')" = forgets ] || fail "another command does not heal what was built of the other text"
[ "$(during : 'echo new > source.c; echo old > source.c')" = keeps ] || fail "a file put back when nothing was built throws the build away"
[ "$(during 'echo new > source.c' :)" = keeps ] || fail "a file that stays changed throws the build away"
[ "$(built)" = "$all|jui//core:a_test" ] || fail "a build does not leave out what depends on a changed file: $(built)"
# the way coders work: a change, then a line broken and put back to see the test red, in a later build
later='echo broken > source.c; echo new > source.c'
[ "$(during "echo new > source.c; touch \"\$SAID/preempt\"; echo '$later' > \"\$SAID/during\"" :)" = keeps ] || fail "a line broken and put back in a file that is left out throws the build away"
[ "$(built)" = "$all|jui//core:a_test|jui//core:a_test" ] || fail "a later build does not leave out what depends on a changed file: $(built)"
[ "$(during 'echo new > source.c; touch half "$SAID/preempt"; (sleep 1; rm half) > /dev/null 2>&1 &' :)" = keeps ] || fail "it does not wait for a BUCK file half written"
[ "$(built)" = "$all|jui//core:a_test|jui//core:a_test" ] || fail "it builds while nobody knows what depends on a changed file: $(built)"
# one at a time, and closing.sh ends it first
touch "$work/hold" && : > "$work/calls"
.github/factory/warm.sh > /dev/null
comes test -s "$work/building" || fail "it does not build"
.github/factory/warm.sh | grep -q 'runs already' || fail "a second one starts beside the first"
build=.github/ci/build.sh
stand_in() { printf '#!/usr/bin/env bash\n! kill -0 "$(cat "$SAID/building")" 2> /dev/null || touch "$SAID/beside"\necho "%s"\nexit %s\n' "$2" "$3" > "$1" && chmod +x "$1"; }
stand_in .github/ci/gate_job.sh "gate_job: every check passed" 0
stand_in "$build" "result files 2, tests 3, passed 3" 0
stand_in .github/factory/check.sh "CHECKS GREEN: 4" 0
stand_in .github/factory/counts.sh "counts: nothing to count" 0
stand_in .github/factory/conformance.sh "conformance: nothing to judge" 0
.github/factory/closing.sh > "$work/said" 2>&1 || { cat "$work/said" >&2; fail "closing.sh is not green after it"; }
[ ! -e "$work/beside" ] || fail "the build in the background still runs beside the closing checks"
[ "$(tail -n 1 "$work/said")" = "CHECKS GREEN: 4" ] || fail "closing.sh ends with another line"
stand_in "$build" "result files 2, tests 3, passed 2" 1
! .github/factory/closing.sh > "$work/said" 2>&1 && [ "$(tail -n 1 "$work/said")" = "CHECKS RED: ${build##*/}" ] || fail "a red ${build##*/} is not red"
.github/factory/warm.sh end || fail "an end without a build is no success"
stand_in "$build" "result files 2, tests 3, passed 3" 0
rm "$work/hold" && echo old > source.c && echo 'echo new > source.c; echo old > source.c' > "$work/during"
begin
comes done_line || fail "it does not come to its end once more"
touch "$work/stuck"
! .github/factory/closing.sh > "$work/said" 2>&1 && grep -q '^CHECKS RED: the build in the background' "$work/said" || fail "closing.sh goes on with what Buck2 could not forget"
echo "factory_warm_test: ok"
