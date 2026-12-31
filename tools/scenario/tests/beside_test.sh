#!/usr/bin/env bash
# tools/scenario/tests/beside_test.sh: beside.sh plays every step of self_test.sh side by side and is green only when each has ended by itself
# with 0: a step that is red, killed, hangs, never ran or stands in the file in a way that would leave it out turns it red; two red ones are both
# named and told whole, in the order of the file; it plays no more at once than it may; two runs in one place do not touch each other; and no
# process is left, also when it is killed itself, while no signal goes to a process that is not a child of the one that sends it.
# The steps are stand-ins that do what $SAID/NAME says. At the end the real self_test.sh: it calls every test beside it, and has every step of `real_steps`.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "${work:?}"' EXIT
export SAID="$work/said"
script="$work/repo/tools/scenario/tests/self_test.sh"
mkdir -p "$SAID" "$work/bin" "$(dirname "$script")"
cp "$root"/tools/scenario/tests/{beside.sh,keep.c} "$(dirname "$script")/"
cat > "$work/head" <<'S'
#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)" work="$SAID/out" long=(five)
prepare() { :; }
kill() { [[ "${*: -1}" != -* ]] || echo "$*" >> "$SAID/groups"; builtin kill "$@"; }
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
# keep.c as it is, but each signal that it sends is noted first: to whom, whose child that is, and who sends it
cat > "$work/watch.c" <<'S'
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
extern int __real_kill(pid_t pid, int sig);
int __wrap_kill(pid_t pid, int sig) {
  char path[64], buf[512], parent[32] = "nobody", line[128];
  snprintf(path, sizeof(path), "/proc/%ld/stat", (long)pid);
  int handle = open(path, O_RDONLY);
  if (handle >= 0) {
    ssize_t got = read(handle, buf, sizeof(buf) - 1);
    close(handle);
    if (got > 0) {
      buf[got] = '\0';
      char *mark = strrchr(buf, ')');
      if (mark && mark[1] == ' ' && mark[2] && mark[3] == ' ') {
        char *end = strchr(mark + 4, ' ');
        if (end) *end = '\0';
        snprintf(parent, sizeof(parent), "%s", mark + 4);
      }
    }
  }
  const char *said = getenv("SAID");
  if (said) {
    char log[256];
    snprintf(log, sizeof(log), "%s/signals", said);
    int out = open(log, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (out >= 0) {
      int len = snprintf(line, sizeof(line), "%ld %s %ld\n", (long)pid, parent, (long)getpid());
      if (len <= 0 || write(out, line, (size_t)len) != len) abort();
      close(out);
    }
  }
  return __real_kill(pid, sig);
}
S
real_cc="$(command -v "${CC:-cc}")"
cat > "$work/bin/cc" <<S
#!/bin/sh
case " \$* " in
  *"/keep.c"*) exec "$real_cc" "\$@" -Wl,--wrap=kill "$work/watch.c" ;;
  *) exec "$real_cc" "\$@" ;;
esac
S
chmod +x "$script" "$work/bin/nproc" "$work/bin/sed" "$work/bin/cc"
export CC="$work/bin/cc"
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
gone() { # gone FILE: the processes whose numbers stand in FILE end within 30 s
  local try pid left
  for try in {1..300}; do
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
SECONDS=0
judge 0 "self_test: ok: 8 steps"
within=$((5 + 2 * SECONDS)) # the seconds for a step that never ends: with much other work here the green ones beside it need longer too
every
[ "$(cut -d ' ' -f 2 "$SAID/played" | sort -u | wc -l)" = 8 ] && [ "$(cut -d ' ' -f 3 "$SAID/played" | sort -u | wc -l)" = 8 ] || fail "two steps have one folder"
[ -z "$(ls -A "$SAID/out")" ] || fail "a green run leaves its folder"
[ ! -e "$SAID/groups" ] || fail "a signal goes to the number of a group whose processes have all ended: $(tr '\n' ',' < "$SAID/groups")"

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
echo 'sleep 3000' > "$SAID/two"
echo "trap '' TERM; echo \$\$ > \"\$SAID/pids\"; while :; do sleep 0.1; done" > "$SAID/six"
SELF_TEST_WITHIN="$within" judge 1 "self_test: RED: two, six"
every
for name in two six; do says "---- $name: it does not end within $within s; all that it said:"; done
gone "$SAID/pids"
rm "${SAID:?}/six"
for code in 1 124 137 255; do
  echo "exit $code" > "$SAID/two"
  judge 1 "self_test: RED: two"
done
echo 'exit 254' > "$SAID/two" # as bash does when it cannot start a process
judge 1 "self_test: RED: two"
grep -q '^---- two: exit 254 after [0-9]* s: .*can start no process' "$work/told" || fail "a process that could not be started is told as something else"
# who plays the steps is killed: what has no result is red
of() { sed 's/^.*) //' "/proc/$2/stat" | cut -d ' ' -f "$1"; } # of 2 PROCESS: its parent, of 3 PROCESS: its group
{ declare -f of; echo 'kill -KILL -- "-$(of 3 "$(of 2 "$PPID")")"; sleep 1'; } > "$SAID/two"
SELF_TEST_BESIDE=1 judge 1 "self_test: RED: two, three, four, six, seven, eight"
says "---- three: it was not played to its end; all that it said:"
# and a result that was cut off while it was written is none
sed -i '1i printf 0 > "$work/../.beside/code.two"; printf "0 0" > "$work/../.beside/code.three"' "$SAID/two"
SELF_TEST_BESIDE=1 judge 1 "self_test: RED: two, three, four, six, seven, eight"

# no process is left: of a step that ends, of a step that forks again and again, of a run that ends by a signal, of one that is killed
cat > "$SAID/two" <<'S'
sleep 300 & echo $! > "$SAID/pids"
# these two take a group and a session of their own
timeout 300 bash -c 'echo "$PPID $$" | tr " " "\n" >> "$SAID/pids"; exec sleep 300' &
setsid bash -c 'echo $$ >> "$SAID/pids"; sleep 300 & wait' &
until [ "$(wc -l < "$SAID/pids")" = 4 ]; do sleep 0.05; done
S
judge 0 "self_test: ok: 8 steps"
gone "$SAID/pids"
cat > "$SAID/two" <<'S'
rm -f "$SAID/refork_ready"
mkfifo "$SAID/refork_ready"
bash -c 'trap "" TERM HUP; echo $$ > "$SAID/pids"; echo go > "$SAID/refork_ready"; while :; do (trap "" TERM HUP; :) & done' &
read -r _ < "$SAID/refork_ready"
S
judge 0 "self_test: ok: 8 steps"
gone "$SAID/pids"
for signal in TERM INT HUP KILL; do
  rm "${SAID:?}/pids"
  for name in one two three; do echo 'trap "" TERM HUP; timeout 300 sleep 300 & echo "$$ $!" | tr " " "\n" >> "$SAID/pids"; wait' > "$SAID/$name"; done
  # who starts this test may have told it to ignore a signal (a shell does so with INT for what it starts beside itself, nohup with HUP), and a
  # shell cannot catch what it was told to ignore
  python3 -c 'import os, signal, sys
for each in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP): signal.signal(each, signal.SIG_DFL)
os.execv(sys.argv[1], sys.argv[1:])' "$script" > "$work/told" 2>&1 &
  run=$!
  for try in {1..600}; do [ "$(cat "$SAID/pids" 2> /dev/null | wc -l)" != 6 ] || break; sleep 0.1; done
  [ "$(wc -l < "$SAID/pids")" = 6 ] || fail "the steps do not start"
  # the fourth lane has played the other five: a step that it began after the move below would tell, behind the last line, that the folder is gone
  others=0
  for try in {1..600}; do
    others="$(find "$SAID/out" -name 'code.*' ! -name '*.new' | wc -l)"
    [ "$others" != 5 ] || break
    sleep 0.1
  done
  [ "$others" = 5 ] || fail "$others of the other 5 steps end"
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
[ -s "$SAID/signals" ] || fail "keep.c sent no signal, so the next line tries nothing"
awk '$1 <= 1 || $2 != $3 { exit 1 }' "$SAID/signals" || fail "a signal goes to a process that is no child of the sender: $(tr '\n' ',' < "$SAID/signals")"
cat > "$work/pid_unit.c" <<S
#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#define main keep_orig_main
#include "$(dirname "$script")/keep.c"
#undef main
static int sent_count;
int __wrap_kill(pid_t pid, int sig) { (void)pid; (void)sig; sent_count++; return 0; }
int main(void) {
  pid_t bad[] = {0, 1, -1, -300, INT_MIN};
  for (size_t index = 0; index < sizeof(bad) / sizeof(bad[0]); index++) {
    if (end_process(bad[index], SIGSTOP) || end_process(bad[index], SIGKILL) || sent_count != 0) return 1;
  }
  return end_process(300, SIGSTOP) && end_process(300, SIGKILL) && sent_count == 2 ? 0 : 1;
}
S
"$real_cc" -std=c17 -O2 -Wall -Wextra -Werror -Wl,--wrap=kill -o "$work/pid_unit" "$work/pid_unit.c" 2> "$work/told" || fail "cannot build keep.c pid unit test"
"$work/pid_unit" 2>> "$work/told" || fail "keep.c would send a signal to what is no number of a process"

# two runs in one place: the first is red, the second green and wholly within the time of the first
echo '[ -e "$SAID/second" ] || exit 1' > "$SAID/five"
echo '[ -e "$SAID/second" ] || until [ -e "$SAID/release" ]; do sleep 0.1; done' > "$SAID/two"
"$script" > "$work/first" 2>&1 &
run=$!
for try in {1..600}; do [ -z "$(find "$SAID/out" -name code.five)" ] || break; sleep 0.1; done
touch "$SAID/second"
judge 0 "self_test: ok: 8 steps"
touch "$SAID/release"
code=0
wait "$run" || code=$?
cp "$work/first" "$work/told"
[ "$code" = 1 ] && [ "$(tail -n 1 "$work/told")" = "self_test: RED: five" ] || fail "beside a second run in the same place the first exits $code"
[ "$(ls "$SAID/out" | wc -l)" = 1 ] || fail "of a red and a green run not just the folder of the red one is there"
rm "${SAID:?}/five" "${SAID:?}/two" "${SAID:?}/second" "${SAID:?}/release"
judge 0 "self_test: ok: 8 steps"
[ -z "$(ls -A "$SAID/out")" ] || fail "the folder of a run that is over is not cleared by the next one"

# how many at once
at_once() { # at_once NUMBER: the most steps that ran at the same time
  local most
  most="$(awk '{ now += $0 == "+" ? 1 : -1; if (now > most) most = now } END { print most }' "$SAID/now")"
  [ "$most" = "$1" ] || fail "$most at once, not $1"
}
# each stays until as many have begun as ought to run beside each other, however slowly they start, and a moment longer, for one too many to be seen
for name in "${steps[@]}"; do
  echo 'for try in {1..600}; do [ "$(grep -cF + "$SAID/now")" -lt "$(cat "$SAID/many")" ] || break; sleep 0.05; done; sleep 0.4' > "$SAID/$name"
done
echo 1 > "$SAID/many"
SELF_TEST_BESIDE=1 judge 0 "self_test: ok: 8 steps"
at_once 1
[ "$(head -n 1 "$SAID/played" | cut -d ' ' -f 1)" = five ] || fail "the long step does not begin first"
echo 2 | tee "$SAID/nproc" > "$SAID/many"
SELF_TEST_BESIDE=5 judge 0 "self_test: ok: 8 steps"
at_once 2 # the variable does not raise it
echo 64 > "$SAID/nproc"
echo 6 > "$SAID/many"
SELF_TEST_BESIDE=8 judge 0 "self_test: ok: 8 steps"
at_once 6
echo "300000 100000" > "$SAID/cpu.max"
echo 3 > "$SAID/many"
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

# the real one: a step that is added, renamed or taken away changes this list too
real_steps=(wrong_scenario platform_kinds one_list_two_themes invariants running_clock not_shown not_sent page_changed refused_messages
  unknown_keys a11y_texts cadence text_scale opening session ring_many ring_secret ring_late_regex ring_cadence low_contrast tall_frame bands
  contrast_rows sdk_tables touch_session shrink same_seed touch_run stepping ux reach hover motion turn smooth gestures large swipe cut finger nest
  over press both twins limits settings rules rest same_look compile late_change script stale_runner template catalog_examples no_matrix_entry
  physics explore_tools_test explore_tools explore_hooks)
holds() { # holds FILE: it has these steps and no others, and each still calls something that it judges
  local name body
  [ "$(sed -nE 's/^step_([a-z0-9_]+)\(\) \{$/\1/p' "$1" | sort)" = "$(printf '%s\n' "${real_steps[@]}" | sort)" ] || return 1
  for name in "${real_steps[@]}"; do
    body="$(sed -n "/^step_$name() {\$/,/^}/p" "$1" | grep -v '^ *#')"
    [[ "$body" == *'broken "'* || "$body" == *'"$root/tools/scenario/'* ]] || return 1
  done
}
: > "$work/told"
real="$root/tools/scenario/tests/self_test.sh"
holds "$real" || fail "self_test.sh has not the steps of the list in this test, or one of them calls nothing"
while read -r fault; do
  sed -E "$fault" "$real" > "$work/faulty"
  ! cmp -s "$real" "$work/faulty" || fail "\"$fault\" changes nothing"
  ! holds "$work/faulty" || fail "the list does not see \"$fault\""
done <<'S'
/^step_cut\(\)/,/^}/d
s/^step_cut\(\)/step_cuts()/
s/^step_cut\(\)/cut_all()/
/^step_cut\(\)/,/^}/{/^  /d; s/^}/  :\n}/}
/^step_cut\(\)/,/^}/s/^  /  # /
S
for each in "$root"/tools/scenario/tests/*_test.mjs; do
  grep -qF "tools/scenario/tests/${each##*/}" "$real" || fail "self_test.sh does not call ${each##*/}"
done
echo "beside_test: ok"
