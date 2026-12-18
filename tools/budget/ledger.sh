#!/usr/bin/env bash
# tools/budget/ledger.sh RECORD: adds RECORD (record.sh) to the ledger, the branch `ledger` of the repository GITHUB_REPOSITORY: one line
# of history.jsonl per commit of main, and latest.json, the newest record, which pull requests compare against. The branch holds nothing
# else and is made, without a parent, the first time. A record whose commit is already in history.jsonl is not added twice.
# GH_TOKEN pushes (contents: write); LEDGER_URL replaces the repository (tests/ledger_test.sh pushes to a bare repository of its own).
# A push that loses a race with another is tried again on the new tip, up to 5 times.
set -euo pipefail
record="$1"
commit="$(jq -r '.commit' "$record")"
url="${LEDGER_URL:-https://github.com/${GITHUB_REPOSITORY}.git}"
auth="AUTHORIZATION: basic $(printf 'x-access-token:%s' "$GH_TOKEN" | base64 -w0)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
git init -q "$work/ledger"
cd "$work/ledger"
git config user.name agent
git config user.email agent@local
remote() { git -c http.extraheader="$auth" "$@"; }

for attempt in 1 2 3 4 5; do
  if remote ls-remote --exit-code --heads "$url" ledger > /dev/null; then
    remote fetch -q --depth 1 "$url" ledger
    git checkout -q -B ledger FETCH_HEAD
  else
    git checkout -q --orphan ledger
    git rm -rq --cached . 2> /dev/null || true
    : > history.jsonl
  fi
  if grep -qF "\"commit\":\"$commit\"" history.jsonl; then
    echo "ledger: $commit is already recorded"
    exit 0
  fi
  jq -c . "$record" >> history.jsonl
  jq . "$record" > latest.json
  git add history.jsonl latest.json
  git commit -q -m "ledger: $commit"
  if remote push -q "$url" HEAD:refs/heads/ledger; then
    echo "ledger: $commit recorded ($(wc -l < history.jsonl) records)"
    exit 0
  fi
  echo "ledger: push $attempt lost a race, trying again" >&2
  sleep $((attempt * 3))
done
echo "ledger: could not push the record of $commit" >&2
exit 1
