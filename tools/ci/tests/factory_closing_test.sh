#!/usr/bin/env bash
# tools/ci/tests/factory_closing_test.sh: .github/factory/closing.sh is green only when its three parts are: each red, killed or missing part, a
# part without its last line, a changed file and a copy that cannot be made turn it red; a time limit is tried again alone. The three
# parts are stand-ins in a small repository. factory_check_test.sh calls it.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/repo/.github/factory" "$work/repo/.github/ci" "$work/repo/gate" "$work/repo/demo"
cd "$work/repo"
cp "$root/.github/factory/closing.sh" .github/factory/
echo buck-out/ > .gitignore
echo before > demo/a.c
export SAID="$work"
gate=.github/ci/gate_job.sh build=.github/ci/build.sh check=.github/factory/check.sh
stand_in() { # stand_in SCRIPT NAME LAST: notes where it ran and what it saw, does what $SAID/NAME says, ends with LAST
  printf '#!/usr/bin/env bash\n{ pwd; echo "$*"; cat demo/a.c demo/new.c; } > "$SAID/%s.saw"\n[ ! -e "$SAID/%s" ] || . "$SAID/%s"\necho "%s"\n' "$2" "$2" "$2" "$3" > "$1"
  chmod +x "$1"
}
stand_in "$gate" gate "gate_job: every check passed"
stand_in "$build" build "result files 2, tests 3, passed 3"
stand_in "$check" check "CHECKS GREEN: 4"
git init -q . && git add -A && git -c user.name=t -c user.email=t@t commit -qm base
echo after > demo/a.c
echo new > demo/new.c
chmod 666 demo/new.c # rights that the umask would cut in the copy
fail() { echo "factory_closing_test: $1" >&2; cat "$work/said" >&2; exit 1; }
judge() { # judge CODE LAST [WORD...]: closing.sh ends with CODE and the last line LAST
  local code=0 want="$1" last="$2"
  shift 2
  .github/factory/closing.sh "$@" > "$work/said" 2>&1 || code=$?
  [ "$code" = "$want" ] || fail "exit $code, not $want"
  [ "$(tail -n 1 "$work/said")" = "$last" ] || fail "the last line is not \"$last\""
  [ "$want" = 0 ] || ! grep -q '^CHECKS GREEN' "$work/said" || fail "a red run says CHECKS GREEN"
}
judge 0 "CHECKS GREEN: 4" HEAD
[ "$(cat "$work/gate.saw")" = "$PWD/buck-out/closing/tree"$'\n\nafter\nnew' ] || fail "gate_job.sh does not run in a copy with the changes"
[ "$(cat "$work/build.saw")" = "$PWD"$'\nlinux buck-out/factory-build\nafter\nnew' ] || fail "the build runs with other words"
[ "$(cat "$work/check.saw")" = "$PWD"$'\nHEAD\nafter\nnew' ] || fail "check.sh runs with other words"
for name in gate build check; do
  script="${!name##*/}"
  echo 'echo "why it is red"; exit 1' > "$work/$name"
  judge 1 "CHECKS RED: $script"
  grep -q 'why it is red' "$work/said" || fail "the reason of $script is not said"
  echo 'kill -KILL $$' > "$work/$name"
  judge 1 "CHECKS RED: $script"
  echo 'exit 0' > "$work/$name"
  judge 1 "CHECKS RED: $script"
  grep -q 'its last line is missing' "$work/said" || fail "a $script that ends early with 0 is not named"
  rm "$work/$name"
done
echo 'echo "a: exit 1"; echo "CHECKS RED: a"; exit 0' > "$work/check"
judge 1 "CHECKS RED: check.sh"
rm "$work/check"
echo 'printf "cut off"; exit 1' > "$work/check"
judge 1 "CHECKS RED: check.sh"
rm "$work/check"
# a file that cannot be read again is no changed file: nothing is brought into the tree
echo 'echo made > demo/made.h; ln -sfn /bin/false "$SAID/bin/sha256sum"' > "$work/gate"
mkdir "$work/bin"
PATH="$work/bin:$PATH" judge 1 "CHECKS RED: the files cannot be read again (is the disk full?)"
[ ! -e demo/made.h ] || fail "a list cut short changed the tree"
rm -r "$work/gate" "$work/bin"
echo 'exit 1' | tee "$work/gate" > "$work/build"
judge 1 "CHECKS RED: ${build##*/}, gate_job.sh"
rm "$work/gate" "$work/build"
mv "$build" "$work/kept"
judge 1 "CHECKS RED: ${build##*/}"
mv "$work/kept" "$build"
# a probe that goes again is nothing; a file that stays comes into the tree, and the others did not see it
echo ': > demo/probe.c; rm demo/probe.c' > "$work/gate"
judge 0 "CHECKS GREEN: 4"
echo 'echo made > demo/made.h; rm demo/new.c' > "$work/gate"
judge 1 "CHECKS RED: gate_job.sh changed files"
[ "$(cat demo/made.h)" = made ] && [ ! -e demo/new.c ] || fail "what gate_job.sh changed is not in the tree"
rm "$work/gate" demo/made.h
echo new > demo/new.c
chmod 666 demo/new.c # rights that the umask would cut in the copy
echo 'echo later > demo/a.c' > "$work/build"
judge 1 "CHECKS RED: files changed while the checks ran"
echo after > demo/a.c
rm "$work/build"
# a time limit beside the others: once more alone, and the second run counts, whatever it says
again='if [ ! -e "$SAID/second" ]; then touch "$SAID/second"; echo "    NOT PLAYED, no time left: one"; echo "CHECKS GREEN: 4, but NOT ALL PLAYED: 1 scenarios missed a sweep"; exit 0; fi'
echo "$again" > "$work/check"
judge 0 "CHECKS GREEN: 4"
rm "$work/second"
printf '%s\necho "CHECKS RED: a"; exit 1\n' "$again" > "$work/check"
judge 1 "CHECKS RED: check.sh"
rm "$work/second" "$work/check"
# the same for a C test of the build, whose result Buck2 has to forget; not when something else is red
printf '#!/bin/sh\necho "$1" >> "$SAID/told"\n' > "$work/buck2" && chmod +x "$work/buck2"
export BUCK2="$work/buck2"
echo 'if [ ! -e "$SAID/second" ]; then touch "$SAID/second"; echo "  //a:b_results c: fail timeout after 10 s"; exit 1; fi' > "$work/build"
judge 0 "CHECKS GREEN: 4"
[ "$(cat "$work/told")" = clean ] || fail "Buck2 keeps the red result"
rm "$work/second" "$work/buck2" && printf '#!/bin/sh\nexit 1\n' > "$work/buck2" && chmod +x "$work/buck2"
judge 1 "CHECKS RED: Buck2 cannot forget its results"
rm "$work/second"
echo 'exit 1' > "$work/gate"
judge 1 "CHECKS RED: ${build##*/}, gate_job.sh"
rm "$work/second" "$work/build" "$work/gate"
unset BUCK2
# two at once, and a place that cannot be written
rm -rf buck-out/closing/logs
echo 'sleep 3' > "$work/gate"
.github/factory/closing.sh > "$work/first" 2>&1 &
until [ -s buck-out/closing/logs/copy.files ]; do sleep 0.1; done
judge 1 "CHECKS RED: another closing.sh runs in this tree"
wait $!
rm "$work/gate"
rm -rf buck-out && echo > buck-out
judge 1 "CHECKS RED: buck-out/closing cannot be written"
echo "factory_closing_test: ok"
