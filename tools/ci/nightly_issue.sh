#!/usr/bin/env bash
# tools/ci/nightly_issue.sh [RUN_JSON]: make a failed nightly on main heard without looking. RUN_JSON is `gh run view ID --json jobs`
# (a file or `-` for stdin; omitted asks gh), with GITHUB_REF refs/heads/main, GITHUB_SERVER_URL, GITHUB_REPOSITORY, GITHUB_RUN_ID and
# GITHUB_SHA. For every failed job (one cut off by its time limit counts: GitHub calls it cancelled) it opens an issue titled
# "nightly: <job> failed" carrying the run link and the failing steps, or comments on the open issue of that title instead of
# opening a second one. FILE_ISSUES=0 only prints what would happen. Exit 0: handled.
set -euo pipefail
if [ "${GITHUB_REF:-}" != refs/heads/main ]; then
  echo "nightly_issue: ${GITHUB_REF:-no ref} is not refs/heads/main, nothing filed"
  exit 0
fi
jobs_json="${1:-}"
if [ -z "$jobs_json" ]; then
  jobs_json="$(gh run view "${GITHUB_RUN_ID:?}" --json jobs)"
elif [ "$jobs_json" = "-" ]; then
  jobs_json="$(cat)"
elif [ -f "$jobs_json" ]; then
  jobs_json="$(cat "$jobs_json")"
fi
failed_jobs="$(printf '%s' "$jobs_json" | jq -r '
  .jobs[]? | select(.conclusion == "failure" or .conclusion == "timed_out" or .conclusion == "cancelled") | . as $job
  | [$job.name, (($job.steps // []) | map(select(.conclusion == "failure" or .conclusion == "timed_out" or .conclusion == "cancelled") | .name) | join(", "))] | @tsv
')"
if [ -z "$failed_jobs" ]; then
  echo "nightly_issue: every job passed"
  exit 0
fi
if [ "${FILE_ISSUES:-1}" != 1 ]; then
  echo "nightly_issue: filing is off (FILE_ISSUES=${FILE_ISSUES:-1})"
  exit 0
fi
run_url="${GITHUB_SERVER_URL:-https://github.com}/${GITHUB_REPOSITORY:-local}/actions/runs/${GITHUB_RUN_ID:-0}"
declare -A seen=()
while IFS=$'\t' read -r name steps; do
  [ -n "$name" ] && [ -z "${seen[$name]:-}" ] || continue
  seen[$name]=1
  title="nightly: $name failed"
  details="$(printf -- '- Failing step: %s' "${steps:-unknown}")"
  body="$(printf 'The nightly workflow job `%s` failed.\n\n- Run: %s\n- Commit: %s\n%s\n' "$name" "$run_url" "${GITHUB_SHA:-local}" "$details")"
  comment="$(printf 'Nightly job `%s` failed again.\n\n- Run: %s\n- Commit: %s\n%s\n' "$name" "$run_url" "${GITHUB_SHA:-local}" "$details")"
  number="$(gh issue list --state open --limit 1000 --json number,title \
    | jq -r --arg t "$title" '.[] | select(.title == $t) | .number' | head -n 1)"
  if [ -n "$number" ]; then
    gh issue comment "$number" --body "$comment" > /dev/null
    echo "nightly_issue: commented on #$number: $title"
  else
    gh issue create --title "$title" --body "$body" > /dev/null
    echo "nightly_issue: opened: $title"
  fi
done <<< "$failed_jobs"
