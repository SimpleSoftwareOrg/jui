#!/usr/bin/env bash
# tools/ci/reuse.sh: did a merge_group run of ci.yml already pass for this very commit? The merge queue puts the commit it tested on main,
# so the push run of ci.yml on main does not test it a second time (job `reuse`, CONTRIBUTING.md, "CI").
# Reads GITHUB_REPOSITORY, GITHUB_SHA and GH_TOKEN (actions: read). Writes `run=<id>` and `record=budget-record-<sha>` to GITHUB_OUTPUT only
# when a merge_group run of GITHUB_SHA has a successful `ci green` job, did not end otherwise, and still has its budget record. Anything
# else (no such run, a failed or unfinished one, a record that is gone, an answer that cannot be read) writes nothing, so every job runs.
# Always exits 0.
set -uo pipefail
repo="$GITHUB_REPOSITORY" sha="$GITHUB_SHA" record="budget-record-$GITHUB_SHA"

api() { gh api "repos/$repo/actions/$1" --jq "$2"; }

candidates() {
  api "workflows/ci.yml/runs?head_sha=$sha&event=merge_group&per_page=100" ".workflow_runs[]
    | select(.head_sha == \"$sha\" and .event == \"merge_group\" and (.status != \"completed\" or .conclusion == \"success\")) | .id"
}

passed() {
  local found
  found="$(api "runs/$1/jobs?filter=latest&per_page=100" '[.jobs[] | select(.name == "ci green") | .conclusion] | join(",")')" || return 1
  [ "$found" = success ] || return 1
  found="$(api "runs/$1/artifacts?name=$record" '[.artifacts[] | select(.expired == false)] | length')" || return 1
  [ "$found" = 1 ]
}

runs="$(candidates)" || { echo "reuse: the runs of $sha could not be read: every job runs"; exit 0; }
for run in $runs; do
  [[ "$run" =~ ^[0-9]+$ ]] && passed "$run" || continue
  { echo "run=$run"; echo "record=$record"; } >> "$GITHUB_OUTPUT"
  echo "::notice title=reuse::$sha passed in merge group run $run: its jobs do not run again, its budget record goes to the ledger"
  exit 0
done
echo "reuse: no green merge group run of $sha with its budget record: every job runs"
