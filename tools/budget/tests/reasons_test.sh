#!/usr/bin/env bash
# tools/budget/tests/reasons_test.sh: a raised limit without a new reason is red (tools/budget/reasons.sh), in a small repository of its own. Exit 0: every case holds.
set -euo pipefail
tools="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
git init -q "$work/repository"
cd "$work/repository"
git config user.name test
git config user.email test@local
mkdir -p tools/budget/raises
cp "$tools/reasons.sh" tools/budget/
old="lists scroll inside their panel on narrow pages"
new="a person moves the bars with the keyboard"
cat > budgets.json <<JSON
{"targets": {
  "core": {"gz_why": "the plain core and its replay ring together", "buys": {"gz_bytes": "$old"}, "budgets": {"gz_bytes": 1000, "owned_ram_bytes": 4096, "br_bytes": 900}},
  "work": {"frame": 20, "budgets": {"work_move": 12}}}}
JSON
echo "A line is a name, a number and the why" > tools/budget/raises/README
echo "work_move 7.5 each value of a form is read once a frame" > tools/budget/raises/1
git add . && git commit -q -m base

# try NAME WANTED-EXIT SAID JQ-PROGRAM [FILE LINE]: the check after JQ-PROGRAM on budgets.json and LINE in raises/FILE; SAID stands in what it prints
try() {
  local got=0
  git checkout -q -- . && git clean -qfd
  jq --arg old "$old" --arg new "$new" "$4" budgets.json > "$work/changed" && cp "$work/changed" budgets.json
  [ -z "${5:-}" ] || echo "$6" > "tools/budget/raises/$5"
  tools/budget/reasons.sh "${against-HEAD}" > "$work/said" 2>&1 || got=$?
  if [ "$got" = "$2" ] && grep -qF -- "$3" "$work/said"; then echo "ok   $1"
  else echo "FAIL $1: exit $got, wanted $2 and \"$3\""; sed 's/^/     /' "$work/said"; failed=1; fi
}
core=.targets.core
fine="says what that buys"
none="nothing says what that buys" short="fewer than five different words" stale="its reason stood there before this raise"
try "nothing changed" 0 "every limit" .
try "a raise without a reason" 1 "core owned_ram_bytes: the limit goes up from 4096 to 5120, but $none" "$core.budgets.owned_ram_bytes = 5120"
try "it says what to write where" 1 'in budgets.json, in "core" beside "budgets":  "buys": {"owned_ram_bytes": "..."}' "$core.budgets.owned_ram_bytes = 5120"
try "a raise with its reason" 0 "$fine" "$core.budgets.owned_ram_bytes = 5120 | $core.buys.owned_ram_bytes = \$new"
try "a raise of a target that has no reasons yet" 0 "$fine" '.targets.work |= (.budgets.work_move = 13 | .buys = {"work_move": $new})'
try "a lower limit" 0 "$fine" "$core.budgets.owned_ram_bytes = 1024"
try "a limit at another place in the file" 0 "$fine" "$core.budgets |= {br_bytes, owned_ram_bytes, gz_bytes}"
try "another number has the reason" 1 "core owned_ram_bytes: the limit goes up from 4096 to 5120, but $none" "$core.budgets.owned_ram_bytes = 5120 | $core.buys.br_bytes = \$new"
try "a raise that keeps the reason of the last one" 1 "core gz_bytes: the limit goes up from 1000 to 1100, but $stale" "$core.budgets.gz_bytes = 1100"
try "a raise with a new reason in the place of the old" 0 "$fine" "$core.budgets.gz_bytes = 1100 | $core.buys.gz_bytes = \$new"
try "the reason of another limit, copied" 1 "core owned_ram_bytes: the limit goes up from 4096 to 5120, but $stale" "$core.budgets.owned_ram_bytes = 5120 | $core.buys.owned_ram_bytes = \$old"
try "an old reason with other signs, capitals and a number" 1 "$stale" "$core.budgets.gz_bytes = 1100 | $core.buys.gz_bytes = (\$old | ascii_upcase) + \" (#1234)!\""
try "a text that explains something else in the file" 1 "$stale" "$core.budgets.gz_bytes = 1100 | $core.buys.gz_bytes = $core.gz_why"
try "one new reason for two limits" 0 "$fine" "$core.budgets.gz_bytes = 1100 | $core.budgets.br_bytes = 990 | $core.buys = {gz_bytes: \$new, br_bytes: \$new}"
try "two raises, one reason: the other is named" 1 "core br_bytes: the limit goes up from 900 to 990, but $none" "$core.budgets.gz_bytes = 1100 | $core.budgets.br_bytes = 990 | $core.buys.gz_bytes = \$new"
for empty in "" " " "..." "TODO" "new features" "more more more more more more" "a b c d e f g" "1 2 3 4 5 6 7"; do
  try "the reason \"$empty\"" 1 "core gz_bytes: the limit goes up" "$core.budgets.gz_bytes = 1100 | $core.buys.gz_bytes = \"$empty\""
done
try "a reason that is no text" 1 "$short" "$core.budgets.gz_bytes = 1100 | $core.buys.gz_bytes = 7"
try "reasons that are no list" 1 "$none" "$core.budgets.gz_bytes = 1100 | $core.buys = \$new"
try "a new limit of a target" 0 "$fine" "$core.budgets.file_bytes = 9000"
try "a new target" 0 "$fine" '.targets.dock = {"budgets": {"gz_bytes": 9000}}'

try "more work, old why" 1 "work_move: a line in tools/budget/raises lets it go up to 8 (before: 7.5), but $stale" . 1 "work_move 8 each value of a form is read once a frame"
try "more work, new why" 0 "$fine" . 1 "work_move 8 $new"
try "more work in a file of its own, a wish" 1 "work_move: a line in tools/budget/raises lets it go up to 9 (before: 7.5), but its reason has $short" . 2 "work_move 9 a wish"
try "a number that had no line" 1 "work_type: a line in tools/budget/raises lets it go up to 2 (before: no line), but $none" . 2 "work_type 2"
try "less work, old why" 0 "$fine" . 1 "work_move 7 each value of a form is read once a frame"

unread="budget: the reasons of raised limits cannot be checked"
against="" try "no commit to compare with" 1 "$unread" .
against=0000000000000000000000000000000000000001 try "a commit that is not here" 1 "$unread" .
git checkout -q -- .
: > budgets.json
git commit -q -am "an empty file"
git checkout -q HEAD^
against=HEAD@{1} try "an empty file in the commit to compare with" 1 "$unread: budgets.json (before) holds no targets" .
try "a file here that holds nothing" 1 "$unread: budgets.json (now) holds no targets" empty
try "a file here without targets" 1 "$unread: budgets.json (now) holds no targets" "{}"
try "a file here with an empty list of targets" 1 "$unread: budgets.json (now) holds no targets" '.targets = {}'
git checkout -q -- .
git rm -q budgets.json
git commit -q -m "no file"
git checkout -q HEAD^
against=HEAD@{1} try "a commit without the file" 1 "$unread: commit" .
exit "$failed"
