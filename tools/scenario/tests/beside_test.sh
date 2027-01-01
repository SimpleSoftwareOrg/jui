#!/usr/bin/env bash
# tools/scenario/tests/beside_test.sh: beside.sh plays every step of self_test.sh side by side and is green only when each has ended by itself
# with 0: a step that is red, killed, hangs, never ran or stands in the file in a way that would leave it out turns it red; two red ones are both
# named and told whole, in the order of the file; it plays no more at once than it may; two runs in one place do not touch each other; and no
# process is left, also when it is killed itself, while no signal goes to a process that is not a child of the one that sends it.
# The steps are stand-ins that do what $SAID/NAME says, and the time that keep.c sees goes on only when one of them says so. What is waited for
# writes into a FIFO. At the end the real self_test.sh: it calls every test beside it, and has every step of `real_steps`.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'for job in $(jobs -p); do kill "$job" 2> /dev/null || true; done; rm -rf "${work:?}"' EXIT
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
wait() { # all lanes are there when `lanes` waits for them
  local all
  all="$(jobs -p)"
  [ "$#" != 0 ] || [ ! -p "$SAID/events" ] || echo "lanes $(wc -w <<< "$all")" > "$SAID/events"
  builtin wait "$@"
}
pass() { # pass STEP MS: the time of this step goes on by MS; comes back when keep.c has seen that and lets the step go on
  echo "$2" > "$work/../.beside/code.$1.time"
  timeout 60 head -n 1 < "$work/../.beside/code.$1.moved" > /dev/null || { echo "keep.c does not see the time"; exit 1; }
}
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
# keep.c as it is, but each signal that it sends is noted first: to whom, whose child that is, and who sends it. Its clock stands still but for
# what `pass` says; when nothing at all happens for two minutes, the time of the step is over. A result that is there goes into $SAID/ended.
cat > "$work/watch.c" <<'S'
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
extern int __real_kill(pid_t pid, int sig);
extern int __real_poll(struct pollfd *items, nfds_t count, int limit_ms);
extern int __real_rename(const char *from, const char *into);
static long long clock_ms = 1000, ahead_ms;
static int time_fd = -1, moved_fd = -1, asked, looks;
static int make_fifo(const char *result, const char *ending) {
  char path[4096];
  snprintf(path, sizeof(path), "%s.%s", result, ending);
  return mkfifo(path, 0600) == 0 ? open(path, O_RDWR | O_CLOEXEC) : -1;
}
__attribute__((constructor)) static void make_clock(int count, char **words) {
  if (count < 4) return;
  time_fd = make_fifo(words[3], "time");
  moved_fd = make_fifo(words[3], "moved");
}
int __wrap_clock_gettime(clockid_t which, struct timespec *stamp) {
  if (which != CLOCK_MONOTONIC) {
    fprintf(stderr, "beside_test: keep.c takes another clock than the one of the time that passes\n");
    _exit(1);
  }
  if (++looks > 100000) {
    fprintf(stderr, "beside_test: keep.c looks at the clock again and again\n");
    _exit(1);
  }
  stamp->tv_sec = (time_t)(clock_ms / 1000);
  stamp->tv_nsec = (long)(clock_ms % 1000) * 1000000L;
  return 0;
}
int __wrap_poll(struct pollfd *items, nfds_t count, int limit_ms) {
  if (limit_ms == 0 || count != 2) return __real_poll(items, count, limit_ms);
  for (;;) {
    long long step = ahead_ms < limit_ms ? ahead_ms : limit_ms;
    clock_ms += step;
    ahead_ms -= step;
    limit_ms -= (int)step;
    if (limit_ms == 0) return 0;
    if (asked && write(moved_fd, "\n", 1) != 1) abort();
    asked = 0;
    struct pollfd all[3] = {items[0], items[1], {time_fd, POLLIN, 0}};
    int ready = __real_poll(all, 3, 120000);
    if (ready < 0) return ready;
    if (ready == 0) {
      fprintf(stderr, "beside_test: the step neither ends nor says that time passes\n");
      clock_ms += 86400000000LL;
      return 0;
    }
    if (all[2].revents != 0) {
      char text[32];
      ssize_t got = read(time_fd, text, sizeof(text) - 1);
      if (got <= 0) abort();
      text[got] = '\0';
      ahead_ms += atoll(text);
      asked = 1;
      continue;
    }
    items[0] = all[0];
    items[1] = all[1];
    return ready;
  }
}
int __wrap_rename(const char *from, const char *into) {
  int code = __real_rename(from, into);
  const char *said = getenv("SAID"), *name = strstr(into, "/code.");
  char path[4096], line[128];
  if (code != 0 || !said || !name) return code;
  snprintf(path, sizeof(path), "%s/ended", said);
  int out = open(path, O_WRONLY | O_NONBLOCK);
  if (out < 0) return code;
  int len = snprintf(line, sizeof(line), "%s\n", name + strlen("/code."));
  if (len <= 0 || write(out, line, (size_t)len) != len) abort();
  close(out);
  return code;
}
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
  if (pid <= 1) {
    fprintf(stderr, "beside_test: keep.c would send a signal to %ld, which is not one process\n", (long)pid);
    errno = EPERM;
    return -1;
  }
  return __real_kill(pid, sig);
}
S
real_cc="$(command -v "${CC:-cc}")"
cat > "$work/bin/cc" <<S
#!/bin/sh
case " \$* " in
  *"/keep.c"*) exec "$real_cc" "\$@" -Wl,--wrap=kill,--wrap=poll,--wrap=clock_gettime,--wrap=rename "$work/watch.c" ;;
  *) exec "$real_cc" "\$@" ;;
esac
S
chmod +x "$script" "$work/bin/nproc" "$work/bin/sed" "$work/bin/cc"
# ends SECONDS: of the processes whose numbers it reads, names those that have not ended within SECONDS
cat > "$work/ends.c" <<'S'
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <unistd.h>
int main(int count, char **words) {
  int limit_ms = count == 2 ? atoi(words[1]) * 1000 : 0;
  long pid = 0;
  while (scanf("%ld", &pid) == 1) {
    struct pollfd item = {(int)syscall(SYS_pidfd_open, pid, 0), POLLIN, 0};
    if (item.fd < 0 && errno == ESRCH) continue;
    if (item.fd < 0) { perror("pidfd_open"); return 1; }
    if (poll(&item, 1, limit_ms) == 1) continue;
    printf("%ld\n", pid);
    limit_ms = 0;
  }
  return 0;
}
S
"$real_cc" -std=c17 -O2 -Wall -Wextra -Werror -o "$work/ends" "$work/ends.c"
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
of() { sed 's/^.*) //' "/proc/$2/stat" | cut -d ' ' -f "$1"; } # of 2 PROCESS: its parent, of 3 PROCESS: its group
TEST_GROUP="$(of 3 "$$")"
export TEST_GROUP
spared=" $TEST_GROUP " # this test, its group and all that it runs under: no fault of beside.sh may end these
for ((above = $$; above > 1; above = $(of 2 "$above"))); do spared+="$above "; done
gone() { # gone FILE [SECONDS]: the processes whose numbers stand in FILE have ended, or do so within SECONDS
  local left pid
  mapfile -t left < <("$work/ends" "${2:-0}" < "$1" || echo unknown)
  [ "${#left[@]}" != 0 ] || return 0
  for pid in "${left[@]}"; do [[ ! "$pid" =~ ^[0-9]+$ || "$pid" -le 1 || "$spared" == *" $pid "* ]] || kill -KILL "$pid" || true; done
  fail "processes are left: ${left[*]}"
}
opened() { # opened NAME: $SAID/NAME is a new FIFO that this test holds open: who writes into it goes on, who reads from it waits
  local held
  rm -f "${SAID:?}/$1"
  mkfifo "$SAID/$1"
  exec {held}<> "$SAID/$1"
}
comes() { # comes NAME NUMBER WHAT: so many lines come into the FIFO $SAID/NAME
  timeout 60 head -n "$2" < "$SAID/$1" > "$work/came" || fail "$(wc -l < "$work/came") of $2 $3"
}
opened never # nobody writes into it
judge 0 "self_test: ok: 8 steps"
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
opened ended
echo 'grep -qxm 1 seven < "$SAID/ended"; echo "it is two"; exit 1' > "$SAID/two"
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
echo 'pass two 90000' > "$SAID/two"
echo "trap '' TERM; echo \$\$ > \"\$SAID/pids\"; pass six 90000" > "$SAID/six"
SELF_TEST_WITHIN=90 judge 1 "self_test: RED: two, six"
every
for name in two six; do says "---- $name: it does not end within 90 s; all that it said:"; done
gone "$SAID/pids"
rm "${SAID:?}/six"
# one ms less is in time
echo 'pass two 89999' > "$SAID/two"
SELF_TEST_WITHIN=90 judge 0 "self_test: ok: 8 steps"
grep -q '; the longest: two 89 s,' "$work/told" || fail "the time that a step took is not told"
for code in 1 124 137 255; do
  echo "exit $code" > "$SAID/two"
  judge 1 "self_test: RED: two"
done
echo 'exit 254' > "$SAID/two" # as bash does when it cannot start a process
judge 1 "self_test: RED: two"
grep -q '^---- two: exit 254 after [0-9]* s: .*can start no process' "$work/told" || fail "a process that could not be started is told as something else"
# who plays the steps is killed, by the number of their group, which must be one of their own: what has no result is red
apart() { [[ "$1" =~ ^[0-9]+$ && "$1" -gt 1 && "$1" != "$TEST_GROUP" ]]; } # apart GROUP
{ declare -f of; echo 'of 3 "$(of 2 "$PPID")" > "$SAID/group"'; } > "$SAID/two"
judge 0 "self_test: ok: 8 steps"
apart "$(cat "$SAID/group")" || fail "the steps do not run in a group of their own, but in $(cat "$SAID/group")"
{ declare -f of apart; echo 'group="$(of 3 "$(of 2 "$PPID")")"; apart "$group"; kill -KILL -- "-$group"; cat <> "$SAID/never"'; } > "$SAID/two"
SELF_TEST_BESIDE=1 judge 1 "self_test: RED: two, three, four, six, seven, eight"
says "---- three: it was not played to its end; all that it said:"
# and a result that was cut off while it was written is none
sed -i '1i printf 0 > "$work/../.beside/code.two"; printf "0 0" > "$work/../.beside/code.three"' "$SAID/two"
SELF_TEST_BESIDE=1 judge 1 "self_test: RED: two, three, four, six, seven, eight"

# no process is left: of a step that ends, of a step that forks again and again, of a run that ends by a signal, of one that is killed
cat > "$SAID/two" <<'S'
mkfifo "$TMPDIR/begun"
exec 9<> "$TMPDIR/begun"
cat <> "$SAID/never" & echo $! > "$SAID/pids"
# these two take a group and a session of their own
timeout 300 bash -c 'echo "$PPID $$" | tr " " "\n" >> "$SAID/pids"; echo > "$TMPDIR/begun"; exec cat <> "$SAID/never"' &
setsid bash -c 'echo $$ >> "$SAID/pids"; cat <> "$SAID/never" & echo > "$TMPDIR/begun"; wait' &
read -r _ <&9
read -r _ <&9
[ "$(wc -l < "$SAID/pids")" = 4 ]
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
  opened begun
  opened ended
  for name in one two three; do echo 'trap "" TERM HUP; timeout 300 cat <> "$SAID/never" & echo "$$ $!" | tr " " "\n" >> "$SAID/pids"; echo > "$SAID/begun"; wait' > "$SAID/$name"; done
  # who starts this test may have told it to ignore a signal (a shell does so with INT for what it starts beside itself, nohup with HUP), and a
  # shell cannot catch what it was told to ignore
  env --default-signal=INT,TERM,HUP "$script" > "$work/told" 2>&1 &
  run=$!
  comes begun 3 "steps start"
  [ "$(wc -l < "$SAID/pids")" = 6 ] || fail "the steps do not start"
  # the fourth lane has played the other five: a step that it began after the move below would tell, behind the last line, that the folder is gone
  comes ended 5 "other steps end"
  while read -r pid; do of 2 "$pid"; done < "$SAID/pids" > "$SAID/parents"
  while read -r pid; do of 2 "$pid"; of 3 "$pid"; done < "$SAID/parents" | grep -vx "$$" | cat "$SAID/parents" - >> "$SAID/pids"
  [ "$signal" != KILL ] && [ "$signal" != HUP ] || mv "$SAID/out" "$SAID/moved" # and the folder is not there any more
  kill "-$signal" "$run"
  code=0
  { [ -z "$("$work/ends" 30 <<< "$run")" ] && wait "$run"; } 2> /dev/null || code=$?
  [ "$code" -gt 128 ] || fail "a run ended by $signal exits $code, or does not end"
  gone "$SAID/pids" 30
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
static volatile int sent_count; // the compiler may think that kill() calls nothing of this file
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
opened begun
opened ended
opened release
echo '[ -e "$SAID/second" ] || { echo > "$SAID/begun"; read -r _ < "$SAID/release"; }' > "$SAID/two"
"$script" > "$work/first" 2>&1 &
run=$!
timeout 60 grep -qxm 1 five < "$SAID/ended" || fail "the first of two runs does not play its step five"
comes begun 1 "step two of the first of two runs"
touch "$SAID/second"
judge 0 "self_test: ok: 8 steps"
echo > "$SAID/release"
code=0
wait "$run" || code=$?
cp "$work/first" "$work/told"
[ "$code" = 1 ] && [ "$(tail -n 1 "$work/told")" = "self_test: RED: five" ] || fail "beside a second run in the same place the first exits $code"
[ "$(ls "$SAID/out" | wc -l)" = 1 ] || fail "of a red and a green run not just the folder of the red one is there"
rm "${SAID:?}/five" "${SAID:?}/two" "${SAID:?}/second" "${SAID:?}/release"
judge 0 "self_test: ok: 8 steps"
[ -z "$(ls -A "$SAID/out")" ] || fail "the folder of a run that is over is not cleared by the next one"

# how many at once
at_once() { # at_once NUMBER: the steps are green, and NUMBER is the most of them that ran at the same time
  local most gate
  opened events
  exec {gate}> "$SAID/gate"
  flock "$gate"
  release "$gate" &
  judge 0 "self_test: ok: 8 steps"
  wait "$!"
  exec {gate}>&-
  most="$(awk '{ now += $0 == "+" ? 1 : -1; if (now > most) most = now } END { print most }' "$SAID/now")"
  [ "$most" = "$1" ] || fail "$most at once, not $1"
}
release() { # release LOCK: gives up LOCK, for which every step waits, when each lane that was made plays one, so one lane too many is seen
  local lanes=9 begun=0 word number
  while [ "$begun" -lt "$lanes" ] && [ "$begun" -lt 8 ]; do
    read -r word number
    if [ "$word" = lanes ]; then lanes="$number"; else begun=$((begun + 1)); fi
  done < "$SAID/events"
  flock -u "$1"
}
for name in "${steps[@]}"; do echo 'echo begun > "$SAID/events"; flock -s "$SAID/gate" true' > "$SAID/$name"; done
SELF_TEST_BESIDE=1 at_once 1
[ "$(head -n 1 "$SAID/played" | cut -d ' ' -f 1)" = five ] || fail "the long step does not begin first"
echo 2 > "$SAID/nproc"
SELF_TEST_BESIDE=5 at_once 2 # the variable does not raise it
echo 64 > "$SAID/nproc"
SELF_TEST_BESIDE=8 at_once 6
echo "300000 100000" > "$SAID/cpu.max"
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
