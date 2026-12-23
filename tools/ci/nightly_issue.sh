#!/usr/bin/env bash
# tools/ci/nightly_issue.sh [RUN_JSON]: make a failed nightly on main heard without looking. RUN_JSON is `gh run view ID --json jobs`
# (a file or `-` for stdin; omitted asks gh), with GITHUB_REF refs/heads/main, GITHUB_SERVER_URL, GITHUB_REPOSITORY, GITHUB_RUN_ID and
# GITHUB_SHA. For every failed job (one cut off by its time limit counts: GitHub calls it cancelled) it opens an issue titled
# "nightly: <job> failed" carrying the run link, the failing steps and the FAIL lines of the job's log (so a second fault of a job that
# stays red is seen), or comments on the open issue of that title instead of opening a second one. FILE_ISSUES=0 only prints what would happen. Exit 0: handled.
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
  | [($job.databaseId // 0), $job.name, (($job.steps // []) | map(select(.conclusion == "failure" or .conclusion == "timed_out" or .conclusion == "cancelled") | .name) | join(", "))] | @tsv
')"
if [ -z "$failed_jobs" ]; then
  echo "nightly_issue: every job passed"
  exit 0
fi
if [ "${FILE_ISSUES:-1}" != 1 ]; then
  echo "nightly_issue: filing is off (FILE_ISSUES=${FILE_ISSUES:-1})"
  exit 0
fi
# The job's FAIL lines, each with the indented findings under it; nothing when the log cannot be read.
fail_lines() { # fail_lines JOB_ID
  [ "$1" != 0 ] || return 0
  local path="repos/${GITHUB_REPOSITORY:-local}/actions/jobs/$1/logs"
  # A newer gh refuses a log with colours without the flag; an older one does not know the flag.
  { gh api --allow-escape-sequences "$path" 2> /dev/null || gh api "$path" 2> /dev/null; } \
    | sed -E 's/^\xef\xbb\xbf//; s/^[0-9TZ:.-]+ //; s/\x1b\[[0-9;]*m//g' \
    | awk '/^FAIL |^not ok / { under = 3; if (++count <= 40) print substr($0, 1, 300); next }
        under > 0 && /^  / { under--; if (count <= 40) print substr($0, 1, 300); next }
        { under = 0 }' || true
}
run_url="${GITHUB_SERVER_URL:-https://github.com}/${GITHUB_REPOSITORY:-local}/actions/runs/${GITHUB_RUN_ID:-0}"
declare -A seen=()
while IFS=$'\t' read -r id name steps; do
  [ -n "$name" ] && [ -z "${seen[$name]:-}" ] || continue
  seen[$name]=1
  title="nightly: $name failed"
  details="$(printf -- '- Failing step: %s' "${steps:-unknown}")"
  lines="$(fail_lines "$id")"
  [ -z "$lines" ] || details="$(printf '%s\n\n```\n%s\n```' "$details" "$lines")"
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
