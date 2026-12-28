# tools/scenario/tests/beside.sh: sourced by self_test.sh, whose functions step_NAME it plays side by side; `beside "$@"` is the last line there.
# Each step is a process of its own, `self_test.sh --step NAME`, with a folder of its own as $work and in it $report and $TMPDIR.
#   SELF_TEST_BESIDE  how many at once: as many as there are processors, 6 at most; a number here only lowers that
#   SELF_TEST_WITHIN  the seconds that one step may take (600); then it is ended and red
# Every step is played to its end, whatever the others do. Green is a step that ends by itself with 0. Of a red one all that it said is told, in the
# order of the steps in the file, then a line for each red one, then the last line with their names. Exit 0 only when every function
# step_NAME was played and is green.
# When a step has ended, what it started is ended too. When self_test.sh ends or is killed, by whatever signal, `guard` ends all that still runs.
stop() { echo "self_test: RED: $*" >&2; exit 1; }
processors() { # how many this process may use; `nproc` says how many the machine has
  local quota=max period=1 all
  all="$(nproc)"
  read -r quota period 2> /dev/null < "/sys/fs/cgroup$(sed -n 's/^0:://p' /proc/self/cgroup)/cpu.max" || true
  if [ "$quota" != max ] && [ "$((quota / period))" -ge 1 ] && [ "$((quota / period))" -lt "$all" ]; then echo "$((quota / period))"; else echo "$all"; fi
}
guard() { # ends what still runs when self_test.sh is gone, that is when nobody holds the other end of its input any more
  local lanes="" word group
  local -A running=()
  trap '' TERM INT HUP
  cat > /dev/null
  # First the group of the lanes, which start the steps: a step says its number while it is in that group, and only then gets its own.
  # Then nobody is left who writes numbers, and the list ends. It comes through a pipe: the folder may be gone.
  read -r lanes <&"$list" || true
  [ -z "$lanes" ] || kill -KILL -- "-$lanes" 2> /dev/null || true
  while read -r word group; do
    if [ "$word" = began ]; then running[$group]=1; else unset "running[$group]"; fi
  done <&"$list"
  for group in "${!running[@]}"; do kill -KILL -- "-$group" 2> /dev/null || true; done
}
lane() { # lane STEP...: plays the next step that no other lane has taken, until there is none
  local name pid code began
  for name; do
    (set -C && : > "$state/taken.$name") 2> /dev/null || continue # the shell's own way to make a file that nobody else has made: not every mkdir can
    began=$SECONDS code=0
    (echo "began $BASHPID" >&"$number" && exec {number}>&- && exec timeout -k 5 "$within" bash "$self" --step "$name") < /dev/null > "$work/$name.said" 2>&1 &
    pid=$!
    wait "$pid" || code=$?
    kill -KILL -- "-$pid" 2> /dev/null || true # `timeout` gives the step a group of its own
    echo "ended $pid" >&"$number"
    echo "$code $((SECONDS - began))" > "$state/code.$name"
  done
}
lanes() { # lanes STEP...
  local count
  set +m
  exec {alive}>&-
  echo "$BASHPID" >&"$number"
  for ((count = 0; count < side; count++)); do lane "$@" & done
  wait
}
result() { read -r code took 2> /dev/null < "$state/code.$1"; } # result STEP: into `code` and `took`
why() { # why STEP: how a red one ended
  local code="" took=0
  if ! result "$1"; then
    echo "it was not played to its end"
  elif [ "$code" = 124 ] || { [ "$code" = 137 ] && [ "$took" -ge "$within" ]; }; then
    echo "it does not end within $within s"
  elif [ "$code" -gt 128 ]; then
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
  [ "${#red[@]}" != 0 ] || return 0
  for name in "${red[@]}"; do
    reason="$(grep -aE -m 1 '^(self_test: |[A-Za-z]*Error\b)' "$work/$name.said" | cut -c 1-200)" || true
    echo "self_test: $name: $(why "$name")${reason:+: ${reason#self_test: }}; alone: ${self#"$root/"} --step $name" >&2
  done
  stop "$(printf '%s\n' "${red[@]}" | paste -sd , | sed 's/,/, /g')"
}
ended() { # whatever ends self_test.sh, nothing of it runs on
  exec {alive}>&- {number}>&-
  { wait "$guard" || true; } 2> /dev/null # without the shell's own words about what the guard killed: the last line is ours
}
play() { # play STEP: this one, in this process
  [ "$(type -t "step_$1")" = function ] || stop "there is no step \"$1\""
  work="$work/$1"
  report="$work/report"
  rm -rf "$work"
  mkdir -p "$work/tmp"
  export TMPDIR="$work/tmp"
  prepare
  "step_$1"
  exit 0
}
beside() {
  local names order name lanes
  self="$(cd "$(dirname "$0")" && pwd)/$(basename "$0")" state="$work/.beside" within="${SELF_TEST_WITHIN:-600}" side="${SELF_TEST_BESIDE:-6}"
  if [ "${1:-}" = --step ]; then play "${2:-}"; fi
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
  rm -rf "$work"
  mkdir -p "$state"
  prepare
  mkfifo "$state/alive" "$state/number"
  exec {alive}<> "$state/alive" {number}<> "$state/number" {end}< "$state/alive" {list}< "$state/number"
  set -m # a group of their own for these two
  (exec {alive}>&- {number}>&- && guard) <&"$end" > /dev/null 2>&1 &
  guard=$!
  exec {end}<&- {list}<&-
  trap ended EXIT
  trap 'echo "self_test: RED: ended by a signal before its steps were played" >&2; exit 143' TERM INT HUP
  lanes "${order[@]}" &
  lanes=$!
  set +m
  wait "$lanes" || true
  told "${names[@]}"
  echo "self_test: ok: ${#names[@]} steps"
}
