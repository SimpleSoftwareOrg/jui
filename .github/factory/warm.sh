#!/usr/bin/env bash
# .github/factory/warm.sh [end]: builds in the background, from the start of a run, what build.sh linux builds, so that closing.sh finds it built.
# It returns at once and decides nothing. Buck2 builds again whatever a later edit touches.
#   - Every other Buck2 command ends the build and goes first; ten seconds after it ended the build goes on, and what was built counts.
#     What is no Buck2 command, like the scan of early.sh, shares the processors with it: six jobs, as many as the box has processors. With three it
#     is not ready when the closing checks begin.
#   - No C test runs here: Buck2 keeps the result of a test, a time limit reached beside other work too. closing.sh runs them all.
#   - closing.sh calls `warm.sh end` before it begins; without a build that runs, that does nothing.
# Its log is buck-out/warm/log. Exit 0; a build that fails here is told by closing.sh.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
place=buck-out/warm config=.github/ci/local.buckconfig
[ "${1:-}" = work ] || { mkdir -p "$place" && exec 8>> "$place/lock"; } || exit 1 # `work` has the lock with descriptor 8 from its start
group="$(cat "$place/group" 2> /dev/null)"
case "${1:-}" in
  end)
    flock -n 8 && exit 0 # the lock is free: nothing runs
    [ -z "$group" ] || kill -TERM -- "-$group" 2> /dev/null
    flock -w 30 8 || echo "warm.sh: the build in the background does not end" >&2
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
    gate/tools/buck2 build --config-file "$config" -j 6 --console simple --preemptible always --keep-going --skip-incompatible-targets \
      --target-platforms "toolchains//:$platform" "@$place/targets" > "$place/said" 2>&1 8>&- || code=$?
    echo "$platform: exit $code after $((SECONDS - began)) s"
    grep -q 'preempted this command' "$place/said" || break
    sleep "${WARM_PAUSE:-10}"
  done
done
echo "warm.sh: done"
