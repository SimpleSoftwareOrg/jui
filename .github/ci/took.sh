# .github/ci/took.sh: sourced by a step of CI. `took NAME` writes as an annotation of the run the seconds since the last call and the
# share of the cores that was busy in them; `took` alone only starts the clock.
was_busy=0 was_all=0 since=0
took() {
  local busy all
  read -r busy all <<< "$(awk '/^cpu /{ idle = $5 + $6; for (i = 2; i <= 9; i++) all += $i; print all - idle, all }' /proc/stat)"
  [ -z "${1:-}" ] || echo "::notice title=metrics::$1=$((SECONDS - since))s busy=$((100 * (busy - was_busy) / (all - was_all + 1)))% of $(nproc) cores"
  since=$SECONDS was_busy=$busy was_all=$all
}
took
