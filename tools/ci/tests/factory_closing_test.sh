#!/usr/bin/env bash
# tools/ci/tests/factory_closing_test.sh: .github/factory/closing.sh is green only when its five parts are: each red, killed or missing part, a
# part without its last line, a changed file, a process ended for want of memory and a copy that cannot be made turn it red; a time limit, and
# only that, is tried again alone. The five parts are stand-ins in a small repository. factory_check_test.sh calls it.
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
gate=.github/ci/gate_job.sh build=.github/ci/build.sh check=.github/factory/check.sh counts=.github/factory/counts.sh conformance=.github/factory/conformance.sh
stand_in() { # stand_in SCRIPT NAME LAST: notes where it ran and what it saw, does what $SAID/NAME says, ends with LAST
  printf '#!/usr/bin/env bash\n{ pwd; echo "$*"; cat demo/a.c demo/new.c; } > "$SAID/%s.saw"\n[ ! -e "$SAID/%s" ] || . "$SAID/%s"\necho "%s"\n' "$2" "$2" "$2" "$3" > "$1"
  chmod +x "$1"
}
stand_in "$gate" gate "gate_job: every check passed"
stand_in "$build" build "result files 2, tests 3, passed 3"
stand_in "$check" check "CHECKS GREEN: 4"
stand_in "$counts" counts "counts: 32 numbers of work within budgets.json"
stand_in "$conformance" conformance "conformance: 7 cases pass, the baseline holds"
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
cmp "$work/check.saw" "$work/counts.saw" && cmp "$work/check.saw" "$work/conformance.saw" || fail "counts.sh or conformance.sh runs with other words"
# what the gate writes for itself goes to the disk, into a folder that is empty at every run
echo 'echo "$TMPDIR $(ls -A "$TMPDIR" | wc -l)" >> "$SAID/temp"; touch "$TMPDIR/left"' > "$work/gate"
judge 0 "CHECKS GREEN: 4"
judge 0 "CHECKS GREEN: 4"
[ "$(sort -u "$work/temp")" = "$PWD/buck-out/closing/tmp 0" ] || fail "the gate has no empty folder of its own on the disk"
rm "$work/gate" "$work/temp"
# the same in a linked worktree, where .git is a file: git answers in the copy, and sees the change there
git worktree add -q "$work/linked" HEAD
cp -a demo/. "$work/linked/demo/"
git init -q --separate-git-dir "$work/gate.git" "$work/linked/gate"
echo 'gitdir: ../../gate.git' > "$work/linked/gate/.git" # as a submodule has it: seen from its own folder
echo 'git status --short > "$SAID/status"; [ "$(git -C gate rev-parse --show-prefix)" = "" ] && git -C gate rev-parse --git-dir | grep -q gate.git || exit 1' > "$work/gate"
(cd "$work/linked" && judge 0 "CHECKS GREEN: 4")
grep -q ' M demo/a.c' "$work/status" || fail "git does not see the change in the copy of a linked worktree"
rm "$work/gate" "$work/status" && git worktree remove --force "$work/linked"
for name in gate build check counts conformance; do
  script="${!name##*/}"
  echo 'echo "why it is red"; exit 1' > "$work/$name"
  judge 1 "CHECKS RED: $script"
  grep -q 'why it is red' "$work/said" || fail "the reason of $script is not said"
  echo 'kill -KILL $$' > "$work/$name"
  judge 1 "CHECKS RED: $script"
  echo 'exit 0' > "$work/$name"
  judge 1 "CHECKS RED: $script"
  grep -q 'its last line is missing' "$work/said" || fail "a $script that ends early with 0 is not named"
  echo "trap 'exit 1' EXIT" > "$work/$name" # all its lines are there, but it ends with 1
  judge 1 "CHECKS RED: $script"
  rm "$work/$name"
done
# not run is no red, and is said
echo 'echo "conformance: NOT run here, GitHub runs it"; exit 0' > "$work/conformance"
judge 0 "CHECKS GREEN: 4"
grep -q '^conformance.sh: green .* | conformance: NOT run here, GitHub runs it$' "$work/said" || fail "it does not say that the suites did not run"
rm "$work/conformance"
echo 'echo "a: exit 1"; echo "CHECKS RED: a"; exit 0' > "$work/check"
judge 1 "CHECKS RED: check.sh"
rm "$work/check"
echo 'echo "not CHECKS GREEN: 4 at all"; exit 0' > "$work/check"
judge 1 "CHECKS RED: check.sh"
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
rm demo/made.h
echo new > demo/new.c
echo 'chmod 755 demo/a.c' > "$work/gate"
judge 1 "CHECKS RED: gate_job.sh changed files"
[ -x demo/a.c ] || fail "the rights that gate_job.sh gave are not in the tree"
chmod 644 demo/a.c
rm "$work/gate"
# a copy that lacks a file
mkdir "$work/bin"
printf '#!/bin/sh\n[ "$1" != -c ] || { shift; exec %s -c --exclude=./demo/new.c "$@"; }\nexec %s "$@"\n' "$(command -v tar)" "$(command -v tar)" > "$work/bin/tar"
chmod +x "$work/bin/tar"
PATH="$work/bin:$PATH" judge 1 "CHECKS RED: the copy for gate_job.sh is not the tree"
rm -r "$work/bin"
echo new > demo/new.c
chmod 666 demo/new.c # rights that the umask would cut in the copy
echo 'echo later > demo/a.c' > "$work/build"
judge 1 "CHECKS RED: files changed while the checks ran"
echo after > demo/a.c
rm "$work/build"
# written and put back: the others may have seen it
echo 'cp -p demo/a.c "$SAID/a.c"; echo other > demo/a.c; cp -p "$SAID/a.c" demo/a.c' > "$work/build"
judge 1 "CHECKS RED: files changed while the checks ran"
grep -q 'though they are as before.* ./demo/a.c$' "$work/said" || fail "a file that was put back is not named"
rm "$work/build"
# what gate_job.sh puts in the place of a link does not go through the link
ln -s a.c demo/link.c
echo 'rm demo/link.c; echo made > demo/link.c' > "$work/gate"
judge 1 "CHECKS RED: gate_job.sh changed files"
[ "$(cat demo/a.c)" = after ] && [ "$(cat demo/link.c)" = made ] || fail "a file was written through a link"
rm "$work/gate" demo/link.c
# the kernel counts the processes that it ended for want of memory
mkdir "$work/bin"
printf '#!/bin/sh\ncase "$2" in *oom_kill*) echo x >> "$SAID/asked"; wc -l < "$SAID/asked" ;; *) exec %s "$@" ;; esac\n' "$(command -v sed)" > "$work/bin/sed"
chmod +x "$work/bin/sed"
PATH="$work/bin:$PATH" judge 1 "CHECKS RED: a process was ended for want of memory"
rm -r "$work/bin"
# a time limit beside the others: once more alone, with the same words, and the second run counts, whatever it says
first='if [ ! -e "$SAID/second" ]; then touch "$SAID/second"; rm "$SAID/check.saw"'
again="$first"'; echo "    NOT PLAYED, no time left: one"; echo "CHECKS GREEN: 4, but NOT ALL PLAYED: 1 scenarios missed a sweep"; exit 0; fi'
echo "$again" > "$work/check"
judge 0 "CHECKS GREEN: 4" HEAD
[ "$(sed -n 2p "$work/check.saw")" = HEAD ] || fail "the second run has other words"
rm "$work/second"
printf '%s\necho "CHECKS RED: a"; exit 1\n' "$again" > "$work/check"
judge 1 "CHECKS RED: check.sh"
rm "$work/second"
slow='echo "both.mjs on changed scenarios: exit 124 | FAIL a: does not end within 60 s"; echo "    FAIL a: does not end within 60 s"'
echo "$first; $slow; echo 'CHECKS RED: both.mjs'; exit 1; fi" > "$work/check"
judge 0 "CHECKS GREEN: 4"
rm "$work/second"
# a limit together with a fault: red, and no second run that could forget the fault
for fault in 'echo "all scenarios: exit 1 | FAIL b"' 'echo "    FAIL scenarios/a: 3 px"' 'echo "smooth.mjs on changed scenarios: exit 2 | broke off: exit 124 | "'; do
  echo "$first; $slow; $fault; echo 'CHECKS RED: both.mjs'; exit 1; fi" > "$work/check"
  judge 1 "CHECKS RED: check.sh"
  rm "$work/second"
done
# many findings in front of a limit, more than a pipe holds
echo "$first; $slow; yes '    FAIL scenarios/a: 3 px' | head -n 20000; echo 'CHECKS RED: both.mjs'; exit 1; fi" > "$work/check"
judge 1 "CHECKS RED: check.sh"
rm "$work/second"
rm "$work/check"
# the same for a C test of the build, whose result Buck2 has to forget; not when something else is red
printf '#!/bin/sh\necho "$1" >> "$SAID/told"\n' > "$work/buck2" && chmod +x "$work/buck2"
export BUCK2="$work/buck2"
built() { # built LINE: the first run of the build says LINE at its end and is red
  printf 'if [ ! -e "$SAID/second" ]; then touch "$SAID/second"; echo "build linux_san: exit 0 in 9 s, 5 outputs"; %s; echo "result files 2, tests 3, passed 2"; exit 1; fi\n' "$1" > "$work/build"
}
limit='echo "  jui//a:b_results a/c: fail timeout after 10 s"'
built "$limit"
judge 0 "CHECKS GREEN: 4"
[ "$(cat "$work/told")" = clean ] || fail "Buck2 keeps the red result"
rm "$work/second"
for fault in 'echo "  jui//a:b_results a/d: fail 1 of 2 checks failed"' 'echo "  jui//a:b_results a/d: fail x: fail timeout after 10 s"' 'echo "  jui//a:e_results: no results"'; do
  built "$limit; $fault"
  judge 1 "CHECKS RED: ${build##*/}"
  rm "$work/second"
done
built "$limit"
rm "$work/buck2" && printf '#!/bin/sh\nexit 1\n' > "$work/buck2" && chmod +x "$work/buck2"
judge 1 "CHECKS RED: Buck2 cannot forget its results"
rm "$work/second"
echo 'exit 1' > "$work/gate"
judge 1 "CHECKS RED: ${build##*/}, gate_job.sh"
rm "$work/second" "$work/build" "$work/gate"
unset BUCK2
# ended by hand: its parts end too; killed: the next run ends the parts that it left
mkfifo "$work/begun" "$work/alive" "$work/held"
exec {begun}<> "$work/begun" {writes}<> "$work/alive" {alive}< "$work/alive" {held}<> "$work/held"
echo 'echo $$ > "$SAID/pid"; echo > "$SAID/begun"; read -r _ < "$SAID/held"' > "$work/gate" # goes on when this test says so or ends
begin() { # closing.sh runs beside this test, and its gate_job.sh has begun
  .github/factory/closing.sh > "$work/first" 2>&1 {held}>&- &
  timeout 60 head -n 1 <&"$begun" > /dev/null || fail "gate_job.sh does not begin"
}
begin
exec {writes}>&- # now only closing.sh and what it started can write into "alive"
kill -TERM $!
! wait $! || fail "ended by hand, it is green"
tail -n 1 "$work/first" | grep -q '^CHECKS RED: closing.sh was ended before its parts: .*gate' || fail "ended by hand, it does not say so"
timeout 60 cat <&"$alive" || fail "a part goes on after closing.sh was ended by hand"
begin
old="$(cat "$work/pid")"
kill -KILL $!
wait $! 2> /dev/null || true
kill -0 "$old" || fail "the part has ended, so the next line shows nothing"
rm "$work/gate"
judge 0 "CHECKS GREEN: 4"
! kill -0 "$old" 2> /dev/null || fail "a part of a killed run goes on beside the next run"
# two at once, and a place that cannot be written
echo 'echo > "$SAID/begun"; read -r _ < "$SAID/held"' > "$work/gate"
begin
rm "$work/gate" # a second one that runs all the same does not wait
judge 1 "CHECKS RED: another closing.sh runs in this tree"
echo >&"$held"
wait $!
rm -rf buck-out && echo > buck-out
judge 1 "CHECKS RED: buck-out/closing cannot be written"
echo "factory_closing_test: ok"
