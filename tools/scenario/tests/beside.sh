# tools/scenario/tests/beside.sh: sourced by self_test.sh, whose functions step_NAME it plays side by side; `beside "$@"` is the last line there.
# Each step is a process of its own, `self_test.sh --step NAME`, with a folder of its own as $work and in it $report and $TMPDIR.
#   SELF_TEST_BESIDE  how many at once: as many as there are processors, 6 at most; a number here only lowers that
#   SELF_TEST_WITHIN  the seconds that one step may take (600); then it is ended and red
# Every step is played to its end, whatever the others do. Green is a step that ends by itself with 0. Of a red one all that it said is told, in the
# order of the steps in the file, then a line for each red one, then the last line with their names. Exit 0 only when every function
# step_NAME was played, its result was read whole, and it is green.
# Each run has a folder of its own, run.XXXXXX in the $work that self_test.sh names, and holds a lock on it as long as anything of the run lives.
# A green run removes it; that of a red or killed one stays to be looked at, and the next run removes those that nobody holds any more.
# keep.c plays a step. When the step has ended, or self_test.sh has, by whatever signal, it ends all that the step started, also what took a
# group or a session of its own. No signal is sent from this file.
stop() { echo "self_test: RED: $*" >&2; exit 1; }
processors() { # how many this process may use; `nproc` says how many the machine has
  local quota=max period=1 all
  all="$(nproc)"
  read -r quota period 2> /dev/null < "/sys/fs/cgroup$(sed -n 's/^0:://p' /proc/self/cgroup)/cpu.max" || true
  if [ "$quota" != max ] && [ "$((quota / period))" -ge 1 ] && [ "$((quota / period))" -lt "$all" ]; then echo "$((quota / period))"; else echo "$all"; fi
}
own() { # makes $work a folder of this run alone
  local place="$work" door old
  mkdir -p "$place"
  exec {door}< "$place"
  flock "$door" # one run at a time: a new folder is locked before another run looks at it
  for old in "$place"/run.*; do [ ! -d "$old" ] || flock -n "$old" rm -rf "$old" || true; done
  work="$(mktemp -d "$place/run.XXXXXX")" # not mkdir, which is not on every machine the one that says who was first
  exec {held}< "$work" {again}< "$work"
  flock "$held"
  exec {door}<&-
}
lane() { # lane STEP...: plays the next step that no other lane has taken, until there is none
  local name code
  for name; do
    (set -C && : > "$state/taken.$name") 2> /dev/null || continue # the shell's own way to make a file that nobody else has made
    code=0
    "$state/keep" "$within" "$end" "$state/code.$name" bash "$self" --step "$name" "$work" \
      < /dev/null > "$work/$name.said" 2>&1 || code=$?
    [ "$code" != 75 ] || return 0 # self_test.sh is gone
  done
}
lanes() { # lanes STEP...
  local count
  set +m
  exec {alive}>&-
  for ((count = 0; count < side; count++)); do lane "$@" & done
  wait
}
result() { # result STEP: into `code` and `took`; a line that is not whole is none
  read -r code took 2> /dev/null < "$state/code.$1" && [[ "$code $took" =~ ^(late|[0-9]{1,3})\ [0-9]+$ ]] || { code="" took=0; return 1; }
}
why() { # why STEP: how a red one ended
  local code="" took=0
  if ! result "$1"; then
    echo "it was not played to its end"
  elif [ "$code" = late ]; then
    echo "it does not end within $within s"
  elif [ "$code" = 254 ]; then
    echo "exit 254 after $took s: so ends a shell that can start no process, for there are too many or no memory is left"
  elif [ "$code" -gt 128 ] && [ "$code" -le 192 ]; then
    echo "ended by signal $((code - 128)): killed, or out of memory"
  else
    echo "exit $code after $took s"
  fi
}
told() { # told STEP...: the result of every step
  local name code took reason red=() all=()
  for name; do
    code="" took=0
    if result "$name"; then all+=("$took $name"); fi
    [ "$code" != 0 ] || continue
    red+=("$name")
    echo "---- $name: $(why "$name"); all that it said:" >&2
    sed '$a\' "$work/$name.said" >&2 || true
  done
  echo "self_test: ran ${#all[@]} of $# steps, $side side by side, in $SECONDS s; the longest:$(printf '%s\n' "${all[@]}" | sort -rn | head -n 5 | sed -E 's/(.*) (.*)/ \2 \1 s/' | paste -sd ,)"
  if [ "${#red[@]}" = 0 ]; then
    [ "${#all[@]}" = "$#" ] || stop "${#all[@]} results of $# steps"
    return 0
  fi
  for name in "${red[@]}"; do
    reason="$(grep -aE -m 1 '^(self_test: |[A-Za-z]*Error\b)' "$work/$name.said" | cut -c 1-200)" || true
    echo "self_test: $name: $(why "$name")${reason:+: ${reason#self_test: }}; alone: ${self#"$root/"} --step $name" >&2
  done
  stop "$(printf '%s\n' "${red[@]}" | paste -sd , | sed 's/,/, /g')"
}
ended() { # whatever ends self_test.sh, nothing of it runs on: who plays a step holds the lock until all of the step has ended
  local code=$?
  exec {alive}>&- {held}<&-
  flock "$again"
  [ "$code" != 0 ] || rm -rf "$work"
}
play() { # play STEP [FOLDER]: this one, in this process; FOLDER is that of the run it belongs to
  [ "$(type -t "step_$1")" = function ] || stop "there is no step \"$1\""
  prepare
  if [ -n "${2:-}" ]; then
    work="$2"
  else
    own
    trap '[ "$?" != 0 ] || rm -rf "$mine"' EXIT
  fi
  mine="$work" work="$work/$1"
  report="$work/report"
  mkdir -p "$work/tmp"
  export TMPDIR="$work/tmp"
  "step_$1"
  exit 0
}
beside() {
  local names order name lanes state end
  self="$(cd "$(dirname "$0")" && pwd)/$(basename "$0")" within="${SELF_TEST_WITHIN:-600}" side="${SELF_TEST_BESIDE:-6}"
  if [ "${1:-}" = --step ]; then play "${2:-}" "${3:-}"; fi
  [ "$#" = 0 ] || stop "unknown word \"$1\"; --step NAME plays one step"
  [[ "$side" =~ ^[1-9][0-9]{0,3}$ ]] || stop "SELF_TEST_BESIDE is no number from 1"
  [[ "$within" =~ ^[1-9][0-9]{0,4}$ ]] || stop "SELF_TEST_WITHIN is no number of seconds"
  side="$(printf '%s\n' 6 "$side" "$(processors)" | sort -n | head -n 1)"
  # the steps as they stand in the file; one that is written otherwise, or twice, or after the call of `beside`, would be left out
  mapfile -t names < <(sed -nE 's/^step_([a-z0-9_]+)\(\) \{$/\1/p' "$self")
  [ "${#names[@]}" != 0 ] && [ "$(printf 'step_%s\n' "${names[@]}" | sort)" = "$(compgen -A function step_ | sort)" ] || stop "a step does not stand in the file as one \"step_NAME() {\""
  [ "$(tail -n 1 "$self")" = 'beside "$@"' ] || stop "something stands after the call of beside, which would never run"
  for name in "${long[@]}"; do [[ " ${names[*]} " == *" $name "* ]] || stop "long names \"$name\", which is no step"; done
  mapfile -t order < <(printf '%s\n' "${long[@]}" "${names[@]}" | awk 'NF && !seen[$0]++')
  prepare # before there is a lock: what a build leaves running would hold it
  own
  state="$work/.beside"
  mkdir "$state"
  "${CC:-cc}" -std=c17 -O2 -Wall -Wextra -Werror -o "$state/keep" "$root/tools/scenario/tests/keep.c" || stop "cannot build keep.c"
  mkfifo "$state/alive"
  exec {alive}<> "$state/alive" {end}< "$state/alive"
  trap ended EXIT
  trap 'echo "self_test: RED: ended by a signal before its steps were played" >&2; exit 143' TERM INT HUP
  set -m # a group of their own: a signal to the group of self_test.sh ends that one, and by its end everything else
  lanes "${order[@]}" &
  lanes=$!
  set +m
  wait "$lanes" || true
  told "${names[@]}"
  echo "self_test: ok: ${#names[@]} steps"
}
