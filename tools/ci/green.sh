#!/usr/bin/env bash
# tools/ci/green.sh: the wait of job `ci green` (ci.yml). The job begins when `gate` has ended, not after `needs` on every job, so that it
# does not get in line for a runner after everything else is done; this asks GitHub for the jobs of this run until all have ended.
# Red unless every job named below is there and succeeded (on a reused commit of main, REUSED not empty: was skipped), and no job of the run
# ended otherwise or is not named here. A job that is not there yet, has not ended, or cannot be read is waited for, GREEN_LIMIT seconds
# (3600) at most: then red. Reads GITHUB_REPOSITORY, GITHUB_RUN_ID, GITHUB_RUN_ATTEMPT and GH_TOKEN (actions: read). Writes to
# GITHUB_OUTPUT `ok=true` or `ok=false`, and `judge=true` when the jobs that measure succeeded, so their budget numbers can be judged.
# The jobs of `beside` are played for the record: nobody waits for them, and one that ended by then without success is a warning.
# The calls: the workflow's token has 1,000 an hour for the whole repository, so it looks every 120 s while more than four jobs are waited
# for, and every 30 s for the last four, to see the end soon.
# A second attempt ("Re-run failed jobs"): attempts/2/jobs lists every job of the run, those not run again too, with run_attempt 2 and the
# times and result of their first run (seen in run 51566403791, 24 December 2026), so they are not waited for as missing.
set -uo pipefail
limit="${GREEN_LIMIT:-3600}"
list="repos/$GITHUB_REPOSITORY/actions/runs/$GITHUB_RUN_ID/attempts/$GITHUB_RUN_ATTEMPT/jobs?per_page=100"

# every job of ci.yml but reuse, ledger and ci green, a matrix job by each of its names (tools/ci/tests/green_test.sh holds this to ci.yml)
measuring=("build linux" "build wasm32" "build android" "web core tests" "web page tests" gate fonts vulkan "desktop log")
others=("scenarios relations" "scenarios changed" "scenarios sweeps" "scenarios gestures" "scenarios presses" "web input tests" "web live 1" "web live 2" "web live 3" "web live 4"
  "web live 5" "web live 6" "web live 7" "web live 8" "web webgl 1" "web webgl 2" "web webgl 3" fuzz conformance)
beside=("web own 1" "web own 2" "web own 3" "web own 4")
# a job that `if` skips is listed once, its matrix not filled in
skipped=("build \${{ matrix.target }}" "web \${{ matrix.tests }} tests" "scenarios \${{ matrix.checks }}" "web \${{ matrix.part }} \${{ matrix.shard }}"
  gate fonts vulkan "desktop log" fuzz conformance)

if [ -n "${REUSED:-}" ]; then want=skipped expected=("${skipped[@]}")
else want=success expected=("${measuring[@]}" "${others[@]}"); fi
declare -A named=()
for name in "${expected[@]}"; do named["$name"]=1; done

declare -A aside=()
for name in "${beside[@]}"; do aside["$name"]=1; done

declare -A state=()
declare -A told=()
rows=""
# fills state (name -> what is wrong with it, empty: nothing) and the names still waited for
look() {
  local name status conclusion
  state=() waiting=() told=()
  while IFS=$'\t' read -r name status conclusion; do
    case "$name" in "" | reuse | ledger | "ci green") continue ;; esac
    [ -z "${aside[$name]:-}" ] || { told["$name"]="$conclusion"; continue; }
    if [ "$status" != completed ]; then state["$name"]="has not ended ($status)" waiting+=("$name")
    elif [ -z "${named[$name]:-}" ]; then state["$name"]="is not named in tools/ci/green.sh ($conclusion)"
    elif [ "$conclusion" != "$want" ]; then state["$name"]="ended $conclusion, not $want"
    else state["$name"]="${state[$name]:-}"; fi
  done <<< "$rows"
  for name in "${expected[@]}"; do
    [ -n "${state[$name]+there}" ] || { state["$name"]="is not there" waiting+=("$name"); }
  done
}

start=$SECONDS
late=""
while :; do
  if found="$(timeout 60 gh api --paginate "$list" --jq '.jobs[] | [.name, .status, .conclusion // "none"] | @tsv')"; then rows="$found"
  else echo "the jobs of this run could not be read"; fi
  look
  [ "${#waiting[@]}" != 0 ] || break
  if ((SECONDS - start >= limit)); then late="after $limit s"; break; fi
  echo "$((SECONDS - start)) s: waiting for ${#waiting[@]}: $(printf '%s, ' "${waiting[@]}")"
  sleep "$((${#waiting[@]} > 4 ? 120 : 30))"
done

ok=true
for name in "${!state[@]}"; do
  [ -z "${state[$name]}" ] || { echo "::error title=ci green::$name ${state[$name]}${late:+ $late}"; ok=false; }
done
for name in "${!told[@]}"; do
  case "${told[$name]}" in success | skipped) ;;
    none) echo "::notice title=ci green::$name had not ended; it decides nothing yet" ;;
    *) echo "::warning title=ci green::$name ended ${told[$name]}; it decides nothing yet" ;; esac
done
judge=false
if [ -z "${REUSED:-}" ]; then
  judge=true
  for name in "${measuring[@]}"; do [ -z "${state[$name]}" ] || judge=false; done
fi
[ "$ok" = false ] || echo "every job ${want/success/succeeded}${REUSED:+: run $REUSED did them}"
{ echo "ok=$ok"; echo "judge=$judge"; } >> "$GITHUB_OUTPUT"
