#!/usr/bin/env bash
# .github/factory/warm.sh [end]: builds in the background, from the start of a run, what build.sh linux builds, so that closing.sh finds it built.
# It returns at once and decides nothing. Buck2 builds again whatever a later edit touches.
#   - It works only while no other Buck2 command does: any other one ends the build, and it goes on when Buck2 is idle again (it asks every ten
#     seconds). What was built counts. What is no Buck2 command, like the scan of early.sh, shares the processors with it: six jobs, as many as the box
#     has processors. With three it is not ready when the closing checks begin.
#   - No C test runs here: Buck2 keeps the result of a test, a time limit reached beside other work too. closing.sh runs them all.
#   - Buck2 takes the hash of a file when a build begins, and the compiler reads the file later. A file that is changed in between and put back
#     would leave an object made of the other text, and Buck2 would keep it. So a build leaves out whatever depends on a file that was touched since
#     the start of the run, and the content that any other file had before the build is noted when it is touched during it: when such a
#     file has that content again at the end, which is that of the commit, Buck2 forgets all it built.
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
names() { cut -d ' ' -f 2-; } # of the lines of `times`
touched() { times | LC_ALL=C comm -13 "$place/start" - | names; } # the files that were written since the start of the run, new ones too
note() { # after a build: the content that each file had before it which was touched during it, but not of those that the build left out
  [ -s "$place/times" ] || return 0
  times | LC_ALL=C comm -23 "$place/times" - | names | grep -vxFf "$place/left" > "$place/during"
  LC_ALL=C grep -Ff "$place/during" "$place/sums" >> "$place/moved"
  rm -f "$place/times"
}
came_back() { # a noted file has the noted content now
  [ -s "$place/moved" ] && cut -c 67- "$place/moved" | sort -u | xargs -d '\n' sha256sum 2> /dev/null | grep -qxFf - "$place/moved"
}
choose() { # choose PLATFORM: the targets of the next build. Fails when Buck2 cannot say what depends on a touched file, as with a BUCK file half written
  local files
  touched > "$place/left"
  : > "$place/without"
  if [ -s "$place/left" ]; then
    mapfile -t files < <(sed 's/^\.\///' "$place/left")
    gate/tools/buck2 cquery --config-file "$config" --target-platforms "toolchains//:$1" 'rdeps(//..., owner("%s"))' "${files[@]}" \
      > "$place/found" 2> "$place/said" 8>&- || { echo "$1: Buck2 cannot say what depends on the touched files"; return 1; }
    sed 's/ (.*//' "$place/found" | sort -u > "$place/without" # without the configuration behind the name
  fi
  grep -vxFf "$place/without" "$place/targets" > "$place/chosen"
}
case "${1:-}" in
  end)
    for signal in "" TERM KILL; do
      [ -z "$signal" ] || [ -z "$group" ] || kill "-$signal" -- "-$group" 2> /dev/null # who holds the lock wrote the number of its group here
      if [ -z "$signal" ]; then flock -n 8; else flock -w 20 8; fi && break
      [ "$signal" != KILL ] || { echo "warm.sh: the build in the background does not end" >&2; exit 1; }
    done
    note
    if came_back; then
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
times > "$place/start"
"${BUCK2:-gate/tools/buck2}" targets --config-file "$config" //... 2> "$place/said" 8>&- | grep -v '_results$' > "$place/targets"
for platform in linux_release linux_san; do
  while :; do
    began=$SECONDS code=0
    if choose "$platform" && times > "$place/times" && sources -print0 | xargs -0 -r sha256sum > "$place/sums"; then
      gate/tools/buck2 build --config-file "$config" -j 6 --console simple --preemptible always --exit-when notidle --keep-going \
        --skip-incompatible-targets --target-platforms "toolchains//:$platform" "@$place/chosen" > "$place/said" 2>&1 8>&- || code=$?
      note
      echo "$platform: exit $code after $((SECONDS - began)) s, left out $(wc -l < "$place/without")"
      grep -qE 'preempted this command|daemon is not idle' "$place/said" || break
    fi
    sleep "${WARM_PAUSE:-10}"
  done
done
echo "warm.sh: done"
