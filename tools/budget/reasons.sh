#!/usr/bin/env bash
# tools/budget/reasons.sh BASE: a raised limit says in one sentence what the extra size or work buys. Compares the files here with those of the commit BASE:
#   budgets.json           a budget that is larger than in BASE needs its reason in the same target, "buys": {"<number>": "<sentence>"}
#   tools/budget/raises/   a line for more work than BASE has a line for needs its reason behind the number
# A reason has at least five different words, and its words did not stand in BASE already, whatever numbers and signs are in it: the reason of an earlier
# raise is none for this one. One new sentence may serve several limits. A limit that stays, falls or is new needs none. Nobody judges here how good it is.
# Exit 0: every raise has one; 1: one has none (each is named), or BASE or a file cannot be read.
set -euo pipefail
stop() { echo "budget: the reasons of raised limits cannot be checked: $*" >&2; exit 1; }
cd "$(dirname "$0")/../.."
base="$(git rev-parse -q --verify "${1:-}^{commit}")" || stop "the commit to compare with, '${1:-}', is not in this clone (usage: tools/budget/reasons.sh BASE)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir "$work/before" "$work/now"
git archive --format=tar "$base" budgets.json tools/budget/raises 2> "$work/said" | tar -x -C "$work/before" 2> /dev/null || stop "commit $base: $(tail -n 1 "$work/said")"
cp budgets.json "$work/now/budgets.json" || stop "budgets.json is not here"
mkdir -p "$work/now/tools/budget" && cp -R tools/budget/raises "$work/now/tools/budget/" || stop "tools/budget/raises is not here"
for side in before now; do
  jq -e -s '.[0].targets | type == "object" and length > 0' "$work/$side/budgets.json" > /dev/null 2>&1 || stop "budgets.json ($side) holds no targets"
  find "$work/$side/tools/budget/raises" -name '[0-9]*' -type f -exec awk 1 {} + > "$work/$side/raises"
done
jq -n -r --slurpfile before "$work/before/budgets.json" --slurpfile now "$work/now/budgets.json" --rawfile raises_before "$work/before/raises" --rawfile raises_now "$work/now/raises" '
  def words: ascii_downcase | [scan("\\p{L}+")];
  def lines: split("\n") | map(capture("^\\s*(?<name>work_\\S+)\\s+(?<value>[0-9.]+)\\s*(?<reason>.*)$") | .value |= tonumber);
  ($raises_before | lines) as $lines_before
  | [($before[0] | .. | strings), $lines_before[].reason | words] as $old
  | def fault: if (. // "") == "" then "nothing says what that buys"
      elif type != "string" or (words | map(select(length > 1)) | unique | length) < 5 then "its reason has fewer than five different words"
      elif words as $new | any($old[]; . == $new) then "its reason stood there before this raise"
      else empty end;
    ($now[0].targets | to_entries[] | .key as $target | .value.buys as $buys | .value.budgets // {} | to_entries[]
      | $before[0].targets[$target].budgets[.key] as $limit | select($limit != null and .value > $limit)
      | (try $buys[.key] catch null | fault) as $fault
      | "budget: \($target) \(.key): the limit goes up from \($limit) to \(.value), but \($fault)\nbudget:   write in budgets.json, in \"\($target)\" beside \"budgets\":  \"buys\": {\"\(.key)\": \"...\"}"),
    ($raises_now | lines[] | . as $line | ([$lines_before[] | select(.name == $line.name) | .value] | max) as $limit
      | select($limit == null or .value > $limit) | (.reason | fault) as $fault
      | "budget: \(.name): a line in tools/budget/raises lets it go up to \(.value) (before: \($limit // "no line")), but \($fault)\nbudget:   write there, in the file named after your issue:  \(.name) \(.value) ...")
' > "$work/faults" || stop "budgets.json or a line in tools/budget/raises has an unknown form"
[ -s "$work/faults" ] || { echo "budget: every limit that is higher than in ${base:0:9} says what that buys"; exit 0; }
cat "$work/faults" >&2
echo "budget: in place of the dots goes one new sentence of at least five different words: what does a person get for the extra size or work? Without a gain, make it smaller" >&2
exit 1
