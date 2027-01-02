#!/usr/bin/env bash
# .github/factory/closing.sh [COMMIT]: the closing checks of the brief side by side, each with the words it has alone:
#   .github/ci/gate_job.sh, .github/ci/build.sh linux buck-out/factory-build, .github/factory/check.sh [COMMIT],
#   .github/factory/counts.sh [COMMIT] (the work of the core), .github/factory/conformance.sh [COMMIT] (the A2UI suites, where a2ui's files are)
# gate_job.sh writes probe files into the tree, so it runs in a copy with the uncommitted and the new files, buck-out/closing/tree. A list of all
# files with their SHA-256 says that the copy is the tree, and at the end that nobody changed a file while the checks ran, nor changed one and put it back.
# The C tests of build.sh and the sweeps of check.sh have time limits. When limits were reached beside the others and nothing else is red, in
# that part or in another, the part runs once more alone, and that run counts.
# The last two begin when build.sh has ended.
# One line for each part with its result and seconds, of a red one its last lines, then all that check.sh said. The logs stay in
# buck-out/closing/logs until the next run.
# Exit 0 only when every part ended by itself with 0 and its own last line, no process was ended for want of memory and no file changed: then the last line
# is that of check.sh, CHECKS GREEN. Else the last line is CHECKS RED with what is red, and exit 1.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
root="$PWD" place=buck-out/closing
tree="$place/tree" logs="$place/logs"
stop() { echo "CHECKS RED: $*"; exit 1; }
[ "$#" -le 1 ] || stop "closing.sh takes one commit at most"
mkdir -p "$place" && exec 9> "$place/lock" || stop "$place cannot be written"
flock -n 9 || stop "another closing.sh runs in this tree"
[ ! -x .github/factory/warm.sh ] || .github/factory/warm.sh end 9>&- || stop "the build in the background stands in the way" # it makes room
rm -rf "$logs" && mkdir "$logs" || stop "$logs cannot be written"

declare -A script=([gate]=.github/ci/gate_job.sh [build]=.github/ci/build.sh [check]=.github/factory/check.sh
  [counts]=.github/factory/counts.sh [conformance]=.github/factory/conformance.sh)
declare -A last=([gate]='gate_job: every check passed' [build]='result files [0-9]+, tests [0-9]+, passed [0-9]+' [check]='CHECKS GREEN: [0-9]+(, but NOT ALL PLAYED: .*)?'
  [counts]='counts: (nothing to count|[0-9]+ numbers of work within .*)'
  [conformance]='conformance: (nothing to judge|NOT run here, GitHub runs it|[0-9]+ cases pass, the baseline holds)')
declare -A part=() began=() red=()
unlisted=(-path ./.git -o -path ./gate/.git -o -path ./buck-out -o -path ./gate/toolchains/prefetched -o -name .buckd -o -name .buck2-client -o -path ./cache -o -name __pycache__)

listing() ( # listing FOLDER: every file with its rights and its SHA-256, every link with its aim
  cd "$1" || exit 1
  find . \( "${unlisted[@]}" \) -prune -o \( -type f -printf 'rights %m %p\n' -o -type l -printf 'link %l %p\n' \) | LC_ALL=C sort &&
    find . \( "${unlisted[@]}" \) -prune -o -type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum
)
times() { # times: when each file of the tree was last written or put in its place, which no program can set back
  find . \( "${unlisted[@]}" \) -prune -o ! -type d -printf '%C@ %p\n' | LC_ALL=C sort
}
copy_tree() { # the build output of an earlier copy stays: Buck2 looks at the content of the files
  mkdir -p "$tree" && find "$tree" -mindepth 1 -maxdepth 1 ! -name buck-out -exec rm -rf {} + || return 1
  tar -c --anchored --exclude=./buck-out --exclude=./cache --exclude=./.buck2-client --exclude=./gate/toolchains/prefetched . | tar -x -p -C "$tree" || return 1
  [ -d .git ] || { echo "gitdir: $(git rev-parse --absolute-git-dir)" > "$tree/.git" && echo "gitdir: $(git -C gate rev-parse --absolute-git-dir)" > "$tree/gate/.git"; } || return 1
  [ ! -d gate/toolchains/prefetched ] || cp -rs "$root/gate/toolchains/prefetched" "$tree/gate/toolchains/" # links to its files: Buck2 finds none in a linked folder
}
start() { # start PART FOLDER WORD...: in a process group of its own, without the lock, which a daemon would keep
  local name="$1" folder="$2"
  shift 2
  began[$name]="$(date +%s)"
  set -m
  (cd "$folder" && exec "${script[$name]}" "$@") < /dev/null > "$logs/$name.log" 2>&1 9>&- &
  part[$name]=$!
  set +m
  echo "$! $(born "$!")" >> "$place/groups"
}
born() { sed 's/^.*) //' "/proc/$1/stat" 2> /dev/null | cut -d ' ' -f 20; } # born PROCESS: when it began; its number alone may have a new owner
end_old() { # end_old: a closing.sh that was killed leaves its parts running, and they would write into this copy
  local group began
  [ -e "$place/groups" ] || return 0
  while read -r group began; do
    [[ "$(readlink "/proc/$group/cwd")/" == "$(pwd -P)"/* ]] || continue # a copy of this folder has the list too
    [ -z "$began" ] || [ "$(born "$group")" != "$began" ] || { echo "ended a part of an earlier run: $group"; kill -KILL -- "-$group"; }
  done < "$place/groups"
  rm -f "$place/groups"
}
end_daemon() { [ ! -d "$tree/buck-out/v2" ] || (cd "$tree" && timeout -k 5 30 "${BUCK2:-gate/tools/buck2}" kill) > /dev/null 2>&1 9>&-; } # that of the copy
processors() { # processors: how many the box may use; `nproc` says how many the machine has, and gate_job.sh would start a program for each
  local quota=max period=1 all
  all="$(nproc)"
  read -r quota period 2> /dev/null < "/sys/fs/cgroup$(sed -n 's/^0:://p' /proc/self/cgroup)/cpu.max"
  if [ "$quota" != max ] && [ "$((quota / period))" -ge 1 ] && [ "$((quota / period))" -lt "$all" ]; then echo "$((quota / period))"; else echo "$all"; fi
}
end_parts() {
  local name
  for name in "${!part[@]}"; do kill -TERM -- "-${part[$name]}" 2> /dev/null; done
  echo "CHECKS RED: closing.sh was ended before its parts: ${!part[*]}" # first: there may be little time left
  end_daemon
  exit 1
}
judge() { # judge PART CODE: green is 0 and the last line that only a whole run writes
  local name="$1" code="$2" said why="" took
  unset "part[$name]" "red[$name]"
  took="$(($(stat -c %Y "$logs/$name.log") - began[$name])) s" # its last word: it may have waited here for the part before it
  said="$(tail -n 1 "$logs/$name.log" | tr -d '\0')"
  if [ "$code" -gt 128 ]; then
    why=" (ended by signal $((code - 128)): killed, or out of memory)"
  elif [ "$code" = 0 ] && ! [[ "$said" =~ ^(${last[$name]})$ ]]; then
    why=" (its last line is missing)"
  fi
  if [ "$code" = 0 ] && [ -z "$why" ]; then
    echo "${script[$name]##*/}: green in $took | ${said:0:200}"
    return
  fi
  red[$name]="${script[$name]##*/}"
  echo "${script[$name]##*/}: RED in $took, exit $code$why, all of it in $logs/$name.log"
  [ "$name" = check ] || last_words "$name" "$logs/$name.log"
}
last_words() { # last_words PART LOG: what the part itself says about its faults, else the end
  {
    if [ "$1" = gate ]; then
      grep -aE '^(FAIL|gate_job: failed)' "$2" | tail -n 50
    else
      grep -aE -A 12 '^(\[[^]]*\] )?Action failed: ' "$2" | grep -avE 'Local command: ' | head -n 30
      false
    fi || tail -n 15 "$2"
  } | cut -c 1-300 | sed 's/^/    /'
}
finish() { # finish: waits for every part that was started; one that has ended already keeps its exit status
  local name code
  for name in gate build check counts conformance; do
    [ -n "${part[$name]:-}" ] || continue
    code=0
    wait "${part[$name]}" || code=$?
    judge "$name" "$code"
  done
}
only_limits() { # only_limits PART: a time limit was reached, and every fault that the part names is one
  local log="$logs/$1.log" codes
  if [ "$1" = build ]; then # after the last build come the tests that did not pass, one a line, then the counts
    sed '0,/^build linux_san: exit 0 in /d' "$log" | sed '$d' > "$logs/faults"
    [ -s "$logs/faults" ] && ! grep -qavE '^  [^ ]+_results [^ :]+: fail timeout(: its own processes used [0-9]+ s of CPU while it waited for one| after [0-9]+ s)$' "$logs/faults" && tail -n 1 "$log" | grep -qaxE "${last[build]}"
    return
  fi
  codes="$(sed -nE 's/^[^ |][^|]*: exit ([0-9]+) \|.*/\1/p' "$log" | sort -u | paste -sd ' ')"
  [[ "$codes" =~ ^(0 ?)?(124)?$ ]] && [ -z "$(grep -aE '^    FAIL ' "$log" | grep -avE ': does not end within [0-9]+ s$')" ] &&
    tail -n 1 "$log" | grep -qaE '^CHECKS (GREEN|RED): ' && { [[ "$codes" == *124 ]] || tail -n 1 "$log" | grep -q 'NOT ALL PLAYED'; }
}
killed() { # killed: how many processes the kernel has ended here for want of memory, nothing where it does not say so
  sed -n 's/^oom_kill //p' "/sys/fs/cgroup$(sed -n 's/^0:://p' /proc/self/cgroup)/memory.events" 2> /dev/null
}
differ() { # differ LISTING LISTING: the names of the files that are not the same in both
  diff "$1" "$2" | sed -nE 's/^[<>] (rights [0-7]+ |link .* |\\?[0-9a-f]{64}  )//p' | sort -u
}
bring_back() { # bring_back: what gate_job.sh made or changed in its copy comes into the tree, as when it ran there
  local name
  while IFS= read -r name; do
    if [ -e "$tree/$name" ] || [ -L "$tree/$name" ]; then
      (cd "$tree" && cp -a --remove-destination --parents -- "$name" "$root/")
    else
      rm -f -- "$name"
    fi
  done
}

end_old
times > "$logs/before.times" && listing . > "$logs/before.files" && copy_tree && listing "$tree" > "$logs/copy.files" || stop "the copy for gate_job.sh cannot be made (is the disk full?)"
[ -s "$logs/before.files" ] && cmp "$logs/before.files" "$logs/copy.files" || stop "the copy for gate_job.sh is not the tree"
echo "copied and compared: $(grep -c '^rights ' "$logs/before.files") files in $SECONDS s"
killed_before="$(killed)"
[ -n "$killed_before" ] || echo "this system does not say when it ends a process for want of memory"
trap end_parts TERM INT HUP
rm -rf "$place/tmp" && mkdir "$place/tmp" || stop "$place/tmp cannot be written" # the structure gate writes more than a small /tmp in memory holds
half="$((($(processors) + 1) / 2))"
TMPDIR="$root/$place/tmp" OMP_NUM_THREADS="$half" start gate "$tree" # `nproc` answers with this number, so that its many small programs leave room for the others
start build . linux buck-out/factory-build
start check . "$@"
wait "${part[build]}" # `finish` gets its exit status again. What these two need is built by then, and the box is no longer full of compilers
start counts . "$@"
start conformance . "$@"
finish
again=() real=0
for name in build check; do
  if only_limits "$name"; then again+=("$name"); fi
done
for name in "${!red[@]}"; do [[ " ${again[*]} " == *" $name "* ]] || real=1; done
if [ "$real" = 0 ]; then
  for name in "${again[@]}"; do
    echo "${script[$name]##*/} reached a time limit beside the others: once more alone, this run counts:"
    grep -aE ': fail timeout|: does not end within |NOT PLAYED, ' "$logs/$name.log" | head -n 20 | cut -c 1-300
    mv "$logs/$name.log" "$logs/$name.beside.log"
    if [ "$name" = build ]; then # Buck2 keeps the result of a test, a red one too
      "${BUCK2:-gate/tools/buck2}" clean > "$logs/clean.log" 2>&1 9>&- || red[clean]="Buck2 cannot forget its results"
      start build . linux buck-out/factory-build
    else
      start check . "$@"
    fi
    finish
  done
fi
trap - TERM INT HUP
end_daemon
rm -f "$place/groups"

if [ "$(killed)" != "$killed_before" ]; then
  red[memory]="a process was ended for want of memory"
fi
if ! times > "$logs/after.times" || ! listing . > "$logs/after.files" || ! listing "$tree" > "$logs/copy_after.files"; then # a list cut short says nothing about the files
  red[files]="the files cannot be read again (is the disk full?)"
elif ! cmp -s "$logs/before.files" "$logs/after.files"; then
  red[files]="files changed while the checks ran"
  moved="$(differ "$logs/before.files" "$logs/after.files")"
  echo "changed while the checks ran, so run closing.sh again:" ${moved:0:2000}
elif ! cmp -s "$logs/before.times" "$logs/after.times"; then
  red[files]="files changed while the checks ran"
  moved="$(diff "$logs/before.times" "$logs/after.times" | sed -nE 's/^[<>] [0-9.]+ //p' | sort -u)"
  echo "written while the checks ran, though they are as before, so run closing.sh again:" ${moved:0:2000}
elif ! cmp -s "$logs/copy.files" "$logs/copy_after.files"; then
  red[files]="gate_job.sh changed files"
  made="$(differ "$logs/copy.files" "$logs/copy_after.files")"
  echo "changed by gate_job.sh, now in the tree too, so look at them and run closing.sh again:" ${made:0:2000}
  bring_back <<< "$made"
fi
echo "all of it in $SECONDS s; check.sh says:"
if [ "${#red[@]}" = 0 ]; then
  cat "$logs/check.log" || stop "the log of check.sh cannot be read"
  exit 0
fi
sed 's/^CHECKS GREEN/check.sh alone is green/' "$logs/check.log"
echo # a log cut short ends within a line
stop "$(printf '%s\n' "${red[@]}" | sort | paste -sd , | sed 's/,/, /g')"
