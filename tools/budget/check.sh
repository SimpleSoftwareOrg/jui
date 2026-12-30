#!/usr/bin/env bash
# tools/budget/check.sh RECORD BUDGETS [PREVIOUS]: every number of RECORD (a ledger record, record.sh) against its budget in BUDGETS
# (budgets.json), and, with PREVIOUS (an earlier record), the change since it. Prints a Markdown table, one row per number of every target.
# A number with a budget passes at or below it, a shipped size up to 0.5 % above it (tolerance.jq): the budget in BUDGETS is the fixed point, a size above
# it is named on stderr with what is left. A budget is raised only by changing BUDGETS in the same pull request, where the diff shows it.
# What the raise buys stands beside it, or ci green is red (reasons.sh).
# With BASE_BUDGETS (BUDGETS as it was before the change) a raise cannot walk: a size whose budget is raised is held to the new one exactly; a raise by 0.5 % or
# less is refused, since a size within the 0.5 % needs none; and a number that is still measured keeps its budget.
# A target of BUDGETS with `frame` counts work (tools/work): its table also says how much of one 60 Hz frame on a slow phone each number is.
# Its budgets are ceilings. With JUDGE_ALONE=1 (a pull request's own run; not the merge queue's, where several changes come together and
# PREVIOUS knows none of them) a number of work must also stay within PREVIOUS plus 2 % (at least 0.05 M). A change that is knowingly dearer says so in a file
# of its own, raises/<issue> beside this script (RAISES), one line "work_till_move 1.80 why": up to that, never over the ceiling. A line that
# PREVIOUS plus 2 % (at least 0.05 M) covers by now is printed as spent and may be deleted by whoever changes a budget next.
# With JUDGE_ALONE=1 a total or a raised size that differs from PREVIOUS and has 16 bytes or less left is a
# warning on stderr (#1908): in the merge queue it may go over together with another change. It never changes the exit code.
# Exit 0: every number within its budget; 1: some number over it (each one named on stderr), a target of BUDGETS missing from RECORD,
# a budgeted number missing, or a raise that is refused.
set -euo pipefail
record="$1" budgets="$2" previous="${3:-}"
[ -n "$previous" ] && [ -f "$previous" ] || previous=/dev/null
here="$(dirname "$0")"
raises_dir="${RAISES:-$here/raises}"
raises='{}'
for file in "$raises_dir"/[0-9]*; do
  [ -f "$file" ] || continue
  while read -r name value why || [ -n "$name" ]; do
    [ -n "$name" ] || continue
    [[ "$name" == work_* && "$value" =~ ^[0-9]+(\.[0-9]+)?$ && -n "$why" ]] ||
      { echo "budget: $file: a line is \"work_<name> <number> <why>\", not \"$name $value $why\"" >&2; exit 1; }
    raises="$(jq -c --arg name "$name" --argjson value "$value" '.[$name] = ([.[$name] // 0, $value] | max)' <<< "$raises")"
  done < "$file"
done
# the budget each number is held to: the file's, or for work of a pull request alone the lower one that PREVIOUS and the raises give;
# and up_to, how far it may go: 0.5 % above it for a size whose budget this change does not raise
held="$(jq -c -n -L "$here" --slurpfile budgets "$budgets" --slurpfile base "${BASE_BUDGETS:-$budgets}" --rawfile previous "$previous" --argjson raises "$raises" --arg alone "${JUDGE_ALONE:-}" 'include "tolerance";
  (try ($previous | fromjson) catch {}) as $main
  | $budgets[0] | .targets |= with_entries(.key as $target | .value |= (
      if .frame == null or $alone == "" then . else
        .budgets |= with_entries(.key as $name | .value as $ceiling | ($main.targets[$target][$name]) as $old
          | if $old == null then . else .value = ([$ceiling, ([([$old * 1020, $old * 1000 + 50] | max | floor) / 1000, $raises[$name] // 0] | max)] | min) end) end
      | .up_to = (.budgets | with_entries(.key as $name | .value as $limit
          | if $limit > ($base[0].targets[$target].budgets[$name] // $limit) then . else .value = allowed($name; $limit) end))))')"
if [ -n "${JUDGE_ALONE:-}" ]; then
  jq -r -n --rawfile previous "$previous" --argjson raises "$raises" '(try ($previous | fromjson) catch {}) as $main
    | $raises | to_entries[] | ($main.targets.work[.key]) as $old | select($old != null and .value <= ([$old * 1020, $old * 1000 + 50] | max | floor) / 1000)
    | "budget: spent, delete me: the raise of \(.key) to \(.value); main has \($old)"' >&2
fi
jq -r -n -L "$here" --slurpfile record "$record" --argjson held "$held" --rawfile previous "$previous" --arg alone "${JUDGE_ALONE:-}" --arg actions "${GITHUB_ACTIONS:-}" 'include "tolerance";
  (try ($previous | fromjson | .targets) catch {}) as $main
  | $held.targets | to_entries[] | .key as $target | .value.up_to as $up_to | .value.budgets | to_entries[] | .key as $name | .value as $limit
  | $record[0].targets[$target][$name] as $value | $main[$target][$name] as $old
  | select(shipped($name) and $value != null and $value <= $up_to[$name])
  | ($up_to[$name] - $value) as $left | ($old != null and $value != $old) as $changed
  | (if $changed and $actions != "" then "::warning title=budget room::" else "budget: " end) as $head
  | if $value > $limit then "\($head)\($target) \($name): \($value) is \($value - $limit) B above its budget \($limit), which 0.5 % lets pass; \($left) B left for every later change."
    elif $changed and $alone != "" and $left <= 16 then "\($head)\($target) \($name): \($left) B left (\($value) of \($limit); main has \($old)). Together with another change the merge queue may find it over."
    else empty end' >&2
jq -r -n --slurpfile record "$record" --argjson held "$held" --slurpfile ceilings "$budgets" --rawfile previous "$previous" '
  ($record[0].targets) as $measured
  | (try ($previous | fromjson | .targets) catch {}) as $before
  | ["| target | number | value | budget | change | verdict |", "|---|---|---|---|---|---|"][],
    ($held.targets | to_entries[] | .key as $target | .value.budgets as $limits | .value.up_to as $up_to | .value.frame as $frame
      | ($measured[$target] // {}) as $numbers
      | ($numbers | to_entries | map(select(.value | type == "number")) | map(.key)) as $names
      | (($names + ($limits | keys)) | unique)[] as $name
      | $numbers[$name] as $value
      | $limits[$name] as $limit
      | ($before[$target][$name]) as $old
      | (if $frame == null or $value == null then "" else ", \($value * 100 / $frame | round) % of a frame" end) as $share
      | (if $value == null then "MISSING" elif $limit == null then "-" elif $value <= $limit then "ok"
          elif $value <= $up_to[$name] then "ok, \($value - $limit) B above, \($up_to[$name] - $value) B left" else "OVER" end) as $verdict
      | ($ceilings[0].targets[$target].budgets[$name]) as $ceiling
      | (if $limit == $ceiling then ($limit // "-") else "\($limit) (ceiling \($ceiling))" end) as $bound
      | "| \($target) | \($name) | \($value // "-") | \($bound) | \(if $old == null or $value == null then "-" else (($value - $old) * 1000 | round / 1000 | tostring) end) | \($verdict)\($share) |")'
failures="$(jq -r -n -L "$here" --slurpfile record "$record" --slurpfile budgets "$budgets" --slurpfile base "${BASE_BUDGETS:-$budgets}" --argjson held "$held" 'include "tolerance";
  ($record[0].targets) as $measured
  | ($held.targets | to_entries[] | .key as $target
    | if ($measured[$target] == null) then "\($target): not measured"
      else .value.up_to as $up_to | .value.budgets | to_entries[] | .key as $name | .value as $limit | $measured[$target][$name] as $value
        | if $value == null then "\($target) \($name): not measured"
          elif $value > $up_to[$name] then "\($target) \($name): \($value) is over the budget \($limit)" +
            (if $up_to[$name] > $limit then " and the 0.5 % above it (\($up_to[$name]))" elif tolerated($name) and $limit < allowed($name; $limit) then ", which this change raises: it holds exactly" else "" end)
          else empty end
      end),
    ($base[0].targets | to_entries[] | .key as $target | .value.budgets // {} | to_entries[] | .key as $name | .value as $before | $budgets[0].targets[$target].budgets[$name] as $limit
      | if $limit == null then select($measured[$target][$name] != null) | "\($target) \($name): has no budget any more (\($before) before), but is still measured"
        elif tolerated($name) and $limit > $before and $limit <= allowed($name; $before) then "\($target) \($name): the budget is raised by 0.5 % or less, from \($before) to \($limit); up to \(allowed($name; $before)) the size passes without a raise"
        else empty end)')"
[ -z "$failures" ] || { printf 'budget: %s\n' "$failures" >&2; echo "budget: shrink it, or raise the budget in budgets.json in this pull request, with one sentence beside it that says what that buys (tools/budget/reasons.sh; work: a line in tools/budget/raises/<issue> that says what it buys, which the author writes for up to 5 % over main; more than 5 % needs a maintainer's agreement first; never over the ceiling)" >&2; exit 1; }
