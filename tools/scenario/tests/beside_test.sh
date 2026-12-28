#!/usr/bin/env bash
# tools/scenario/tests/beside_test.sh: beside.sh plays every step of self_test.sh side by side and is green only when each has ended by itself
# with 0: a step that is red, killed, hangs, never ran or stands in the file in a way that would leave it out turns it red; two red ones are both
# named and told whole, in the order of the file; it plays no more at once than it may; and no process is left, also when it is killed itself.
# The steps are stand-ins that do what $SAID/NAME says. At the end the real self_test.sh: it calls every test beside it, and has lost no step.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "${work:?}"' EXIT
export SAID="$work/said"
script="$work/repo/tools/scenario/tests/self_test.sh"
mkdir -p "$SAID" "$work/bin" "$(dirname "$script")"
cp "$root/tools/scenario/tests/beside.sh" "$(dirname "$script")/"
cat > "$work/head" <<'S'
#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)" work="$SAID/out" long=(five)
prepare() { :; }
does() {
  echo "$1 $work $TMPDIR" >> "$SAID/played"
  echo "+" >> "$SAID/now"
  [ ! -e "$SAID/$1" ] || . "$SAID/$1"
  echo "-" >> "$SAID/now"
}
S
steps=(one two three four five six seven eight)
for name in "${steps[@]}"; do printf 'step_%s() {\n  does %s\n}\n' "$name" "$name"; done > "$work/steps"
printf '. "$root/tools/scenario/tests/beside.sh"\nbeside "$@"\n' > "$work/tail"
cat "$work/head" "$work/steps" "$work/tail" > "$script"
printf '#!/bin/sh\ncat "$SAID/nproc"\n' > "$work/bin/nproc"
# the limit of the box, which beside.sh finds with this one call of sed, comes from $SAID/cpu.max
printf '#!/bin/sh\n[ "$2" != "s/^0:://p" ] || { echo "/../../..$SAID"; exit; }\nexec %s "$@"\n' "$(command -v sed)" > "$work/bin/sed"
chmod +x "$script" "$work/bin/nproc" "$work/bin/sed"
echo 4 > "$SAID/nproc"
echo "max 100000" > "$SAID/cpu.max"
export PATH="$work/bin:$PATH"
fail() { echo "beside_test: $1" >&2; cat "$work/told" >&2; exit 1; }
judge() { # judge CODE LAST [WORD...]: self_test.sh ends with CODE and the last line LAST
  local code=0 want="$1" last="$2"
  shift 2
  rm -f "${SAID:?}/played" "${SAID:?}/now"
  "$script" "$@" > "$work/told" 2>&1 || code=$?
  [ "$code" = "$want" ] || fail "exit $code, not $want"
  [ "$(tail -n 1 "$work/told")" = "$last" ] || fail "the last line is not \"$last\""
}
every() { [ "$(cut -d ' ' -f 1 "$SAID/played" | sort)" = "$(printf '%s\n' "${steps[@]}" | sort)" ] || fail "not every step is played once: $(tr '\n' ',' < "$SAID/played")"; }
says() { grep -qxF -e "$1" "$work/told" || fail "it does not say \"$1\""; }
gone() { # gone FILE: the processes whose numbers stand in FILE end within 5 s
  local try pid left
  for try in {1..50}; do
    left=()
    while read -r pid; do
      [ ! -e "/proc/$pid" ] || [ "$(sed 's/^.*) //' "/proc/$pid/stat" 2> /dev/null | cut -c 1)" = Z ] || left+=("$pid")
    done < "$1"
    [ "${#left[@]}" != 0 ] || return 0
    sleep 0.1
  done
  kill -KILL "${left[@]}"
  fail "processes are left: ${left[*]}"
}
judge 0 "self_test: ok: 8 steps"
every
[ "$(cut -d ' ' -f 2 "$SAID/played" | sort -u | wc -l)" = 8 ] && [ "$(cut -d ' ' -f 3 "$SAID/played" | sort -u | wc -l)" = 8 ] || fail "two steps have one folder"

# red: named and told whole, and all the others are played
{ echo 'for number in {1..3000}; do echo "detail $number"; done'; echo 'echo "self_test: two is wrong"; exit 3'; } > "$SAID/two"
judge 1 "self_test: RED: two"
every
[ "$(grep -c '^detail ' "$work/told")" = 3000 ] || fail "what a red step says is not told whole"
grep -q '^self_test: two: exit 3 after [0-9]* s: two is wrong; alone: tools/scenario/tests/self_test.sh --step two$' "$work/told" || fail "the reason does not stand at the end"
# a command that fails in the middle of a step ends it
echo 'false; echo later' > "$SAID/two"
judge 1 "self_test: RED: two"
! grep -qx later "$work/told" || fail "a step goes on after a command that failed"
# two of them, the first of the file ends last
echo 'sleep 1; echo "it is two"; exit 1' > "$SAID/two"
echo 'echo "it is seven"; exit 1' > "$SAID/seven"
judge 1 "self_test: RED: two, seven"
every
[ "$(grep '^it is' "$work/told" | paste -sd ,)" = "it is two,it is seven" ] || fail "the red steps are not told in the order of the file"
rm "${SAID:?}/seven"

# killed, by a signal, and never ending; what ends with 124 or 137 by itself is no green either
for signal in KILL SEGV TERM; do
  echo "kill -$signal \$\$" > "$SAID/two"
  judge 1 "self_test: RED: two"
  every
  grep -q '^---- two: ended by signal ' "$work/told" || fail "a step ended by $signal is not told as such"
done
echo 'sleep 60' > "$SAID/two"
SELF_TEST_WITHIN=2 judge 1 "self_test: RED: two"
every
says "---- two: it does not end within 2 s; all that it said:"
echo "trap '' TERM; echo \$\$ > \"\$SAID/pids\"; while :; do sleep 0.1; done" > "$SAID/two"
SELF_TEST_WITHIN=1 judge 1 "self_test: RED: two"
says "---- two: it does not end within 1 s; all that it said:"
gone "$SAID/pids"
for code in 1 124 137 255; do
  echo "exit $code" > "$SAID/two"
  judge 1 "self_test: RED: two"
done
# who plays the steps is killed: what has no result is red
of() { sed 's/^.*) //' "/proc/$2/stat" | cut -d ' ' -f "$1"; } # of 2 PROCESS: its parent, of 3 PROCESS: its group
{ declare -f of; echo 'kill -KILL -- "-$(of 3 "$(of 2 "$PPID")")"; sleep 1'; } > "$SAID/two"
SELF_TEST_BESIDE=1 judge 1 "self_test: RED: two, three, four, six, seven, eight"
says "---- three: it was not played to its end; all that it said:"

# no process is left: of a step that ends, of a run that ends by a signal, of one that is killed
echo 'sleep 300 & echo $! > "$SAID/pids"' > "$SAID/two"
judge 0 "self_test: ok: 8 steps"
gone "$SAID/pids"
for signal in TERM INT HUP KILL; do
  rm "${SAID:?}/pids"
  for name in one two three; do echo 'trap "" TERM HUP; sleep 300 & echo "$$ $!" | tr " " "\n" >> "$SAID/pids"; wait' > "$SAID/$name"; done
  # who starts this test may have told it to ignore a signal (a shell does so with INT for what it starts beside itself, nohup with HUP), and a
  # shell cannot catch what it was told to ignore
  python3 -c 'import os, signal, sys
for each in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP): signal.signal(each, signal.SIG_DFL)
os.execv(sys.argv[1], sys.argv[1:])' "$script" > "$work/told" 2>&1 &
  run=$!
  for try in {1..100}; do [ "$(cat "$SAID/pids" 2> /dev/null | wc -l)" != 6 ] || break; sleep 0.1; done
  [ "$(wc -l < "$SAID/pids")" = 6 ] || fail "the steps do not start"
  while read -r pid; do of 2 "$pid"; done < "$SAID/pids" > "$SAID/parents"
  while read -r pid; do of 2 "$pid"; of 3 "$pid"; done < "$SAID/parents" | grep -vx "$$" | cat "$SAID/parents" - >> "$SAID/pids"
  [ "$signal" != KILL ] && [ "$signal" != HUP ] || mv "$SAID/out" "$SAID/moved" # and the folder is not there any more
  echo "$run" >> "$SAID/pids"
  kill "-$signal" "$run"
  gone "$SAID/pids"
  code=0
  wait "$run" 2> /dev/null || code=$?
  [ "$code" -gt 128 ] || fail "a run ended by $signal exits $code"
  rm -rf "${SAID:?}/moved"
  [ "$signal" = KILL ] || [ "$(tail -n 1 "$work/told")" = "self_test: RED: ended by a signal before its steps were played" ] || fail "the last line does not say that it was ended"
done
rm "${SAID:?}/one" "${SAID:?}/two" "${SAID:?}/three"

# how many at once
at_once() { # at_once NUMBER: the most steps that ran at the same time
  local most
  most="$(awk '{ now += $0 == "+" ? 1 : -1; if (now > most) most = now } END { print most }' "$SAID/now")"
  [ "$most" = "$1" ] || fail "$most at once, not $1"
}
for name in "${steps[@]}"; do echo 'sleep 0.7' > "$SAID/$name"; done
SELF_TEST_BESIDE=1 judge 0 "self_test: ok: 8 steps"
at_once 1
[ "$(head -n 1 "$SAID/played" | cut -d ' ' -f 1)" = five ] || fail "the long step does not begin first"
echo 2 > "$SAID/nproc"
SELF_TEST_BESIDE=5 judge 0 "self_test: ok: 8 steps"
at_once 2 # the variable does not raise it
echo 64 > "$SAID/nproc"
SELF_TEST_BESIDE=8 judge 0 "self_test: ok: 8 steps"
at_once 6
echo "300000 100000" > "$SAID/cpu.max"
judge 0 "self_test: ok: 8 steps"
at_once 3
for wrong in 0 -1 many; do SELF_TEST_BESIDE="$wrong" judge 1 "self_test: RED: SELF_TEST_BESIDE is no number from 1"; done
for name in "${steps[@]}"; do rm "${SAID:?}/$name"; done

# a step that would be left out
odd="self_test: RED: a step does not stand in the file as one \"step_NAME() {\""
for more in 'step_nine () {' ' step_nine() {' 'function step_nine {' 'step_one() {'; do
  { cat "$work/head" "$work/steps"; printf '%s\n  exit 1\n}\n' "$more"; cat "$work/tail"; } > "$script"
  judge 1 "$odd"
done
{ cat "$work/head" "$work/steps" "$work/tail"; printf 'step_nine() {\n  exit 1\n}\n'; } > "$script"
judge 1 "$odd"
{ cat "$work/head" "$work/steps" "$work/tail"; echo 'false'; } > "$script"
judge 1 "self_test: RED: something stands after the call of beside, which would never run"
{ sed 's/long=(five)/long=(fiv)/' "$work/head"; cat "$work/steps" "$work/tail"; } > "$script"
judge 1 'self_test: RED: long names "fiv", which is no step'
{ cat "$work/head" "$work/steps"; printf 'step_nine() {\n  does nine\n}\n'; cat "$work/tail"; } > "$script"
judge 0 "self_test: ok: 9 steps"
grep -q '^nine ' "$SAID/played" || fail "a new step is not played"
echo 'exit 7' > "$SAID/nine"
judge 1 "self_test: RED: nine"
judge 1 'self_test: RED: there is no step "ten"' --step ten

# the real one
: > "$work/told"
real="$root/tools/scenario/tests/self_test.sh"
[ "$(grep -c '^step_[a-z0-9_]*() {$' "$real")" -ge 60 ] || fail "self_test.sh has lost a step: it had 60"
for each in "$root"/tools/scenario/tests/*_test.mjs; do
  grep -qF "tools/scenario/tests/${each##*/}" "$real" || fail "self_test.sh does not call ${each##*/}"
done
echo "beside_test: ok"
