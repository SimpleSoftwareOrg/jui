#!/usr/bin/env bash
# tools/budget/tests/ledger_test.sh: ledger.sh against a bare repository of its own: the first record makes the branch, the second is added
# on top, the same commit again adds nothing, and latest.json is the newest record. Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
git init -q --bare "$work/remote.git"
echo '{"commit": "aaa", "targets": {"web": {"gz_bytes": 1}}}' > "$work/first.json"
echo '{"commit": "bbb", "targets": {"web": {"gz_bytes": 2}}}' > "$work/second.json"
export LEDGER_URL="file://$work/remote.git" GH_TOKEN=unused GITHUB_REPOSITORY=unused
"$here/../ledger.sh" "$work/first.json" > /dev/null
"$here/../ledger.sh" "$work/second.json" > /dev/null
again="$("$here/../ledger.sh" "$work/second.json")"
ledger() { git --git-dir="$work/remote.git" "$@"; }
failed=0
check() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; failed=1; fi; }
check "two records, one commit each" '[ "$(ledger rev-list --count ledger)" = 2 ]'
check "history holds both, in order" '[ "$(ledger show ledger:history.jsonl | jq -r .commit | tr "\n" " ")" = "aaa bbb " ]'
check "latest is the newest" '[ "$(ledger show ledger:latest.json | jq -r .targets.web.gz_bytes)" = 2 ]'
check "the same commit again adds nothing" '[ "$again" = "ledger: bbb is already recorded" ]'
check "the branch holds only the ledger" '[ "$(ledger ls-tree --name-only ledger | tr "\n" " ")" = "history.jsonl latest.json " ]'
check "the first commit has no parent" '[ "$(ledger rev-list --max-parents=0 ledger | wc -l)" = 1 ]'
exit "$failed"
