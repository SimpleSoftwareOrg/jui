#!/usr/bin/env bash
# .github/factory/warm.sh [end]: builds in the background, from the start of a run, what build.sh linux builds, so that closing.sh finds it built.
# It returns at once and decides nothing. Buck2 builds again whatever a later edit touches.
#   - It works only while no other Buck2 command does: any other one ends the build, and it goes on when Buck2 is idle again (it asks every ten
#     seconds). What was built counts. What is no Buck2 command, like the scan of early.sh, shares the processors with it: six jobs, as many as the box
#     has processors. With three it is not ready when the closing checks begin.
#   - No C test runs here: Buck2 keeps the result of a test, a time limit reached beside other work too. closing.sh runs them all.
#   - Buck2 takes the hash of a file when a build begins, and the compiler reads the file later. A file that is changed in between and put back
#     would leave an object made of the other text. So the hashes are noted before each build, and when a file that changed during one has its
#     old content again at the end, Buck2 forgets all it built.
#   - closing.sh calls `warm.sh end` before it begins: it ends a build that runs and looks for such files. Where nothing ran it does nothing.
# Its log is buck-out/warm/log. Exit 0; a build that fails here is told by closing.sh.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
place=buck-out/warm config=.github/ci/local.buckconfig
[ "${1:-}" = work ] || { mkdir -p "$place" && exec 8>> "$place/lock"; } || exit 1 # `work` has the lock with descriptor 8 from its start
group="$(cat "$place/group" 2> /dev/null)"
sources() { # sources ACTION...: find with ACTION on every file of the repository that a build may read
  local none=(-path ./.git -o -path ./gate/.git -o -path ./buck-out -o -path ./gate/toolchains/prefetched -o -path ./cache -o -name .buck2-client)
  find . \( "${none[@]}" \) -prune -o -type f "$@"
}
times() { sources -printf '%C@ %p\n' | LC_ALL=C sort; } # when each was last written or put in its place, which no program can set back
old() { cut -c 67- "$1" | sort -u | xargs -r -d '\n' sha256sum 2> /dev/null | grep -xFf - "$1"; } # old LIST: the lines of it, "HASH  FILE", that are true now
note() { # note [seen]: after a build, keeps the content that each file had before it and which was touched during it; with `seen` another command
  # has begun since and has seen what is no longer as it was: then only the files count that were put back before
  [ -s "$place/times" ] || return 0
  times | LC_ALL=C comm -23 "$place/times" - | cut -d ' ' -f 2- > "$place/touched"
  LC_ALL=C grep -Ff "$place/touched" "$place/sums" > "$place/before"
  if [ "${1:-}" = seen ]; then old "$place/before"; else cat "$place/before"; fi >> "$place/moved"
  rm -f "$place/times"
}
case "${1:-}" in
  end)
    for signal in "" TERM KILL; do
      [ -z "$signal" ] || [ -z "$group" ] || kill "-$signal" -- "-$group" 2> /dev/null # who holds the lock wrote the number of its group here
      if [ -z "$signal" ]; then flock -n 8; else flock -w 20 8; fi && break
      [ "$signal" != KILL ] || { echo "warm.sh: the build in the background does not end" >&2; exit 1; }
    done
    note
    if [ -s "$place/moved" ] && [ -n "$(old "$place/moved")" ]; then
      echo "warm.sh: a file was changed and put back while it was built: Buck2 builds everything again"
      "${BUCK2:-gate/tools/buck2}" clean > "$place/said" 2>&1 8>&- || { echo "warm.sh: Buck2 cannot forget what it built" >&2; exit 1; }
    fi
    rm -f "$place/moved"
    exit 0
    ;;
  "")
    flock -n 8 || { echo "warm.sh: runs already"; exit 0; }
    setsid "$PWD/.github/factory/warm.sh" work < /dev/null > "$place/log" 2>&1 &
    echo "$!" > "$place/group"
    echo "warm.sh: builds in the background, log in $place/log"
    exit 0
    ;;
  work) ;; # in a process group of its own
  *) echo "usage: warm.sh [end]" >&2; exit 2 ;;
esac
# BUCK2 starts the daemon as for every other command. The builds do without it: it may be a wrapper with its own number of jobs, and Buck2 refuses two.
"${BUCK2:-gate/tools/buck2}" targets --config-file "$config" //... 2> "$place/said" 8>&- | grep -v '_results$' > "$place/targets"
for platform in linux_release linux_san; do
  while :; do
    began=$SECONDS code=0
    times > "$place/times" && sources -print0 | xargs -0 -r sha256sum > "$place/sums"
    gate/tools/buck2 build --config-file "$config" -j 6 --console simple --preemptible always --exit-when notidle --keep-going --skip-incompatible-targets \
      --target-platforms "toolchains//:$platform" "@$place/targets" > "$place/said" 2>&1 8>&- || code=$?
    echo "$platform: exit $code after $((SECONDS - began)) s"
    if grep -q 'preempted this command' "$place/said"; then
      note seen
    else
      note
      grep -q 'daemon is not idle' "$place/said" || break
    fi
    sleep "${WARM_PAUSE:-10}"
  done
done
echo "warm.sh: done"
