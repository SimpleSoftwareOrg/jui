#!/usr/bin/env bash
# platform/web/tests/parts_test.sh: the parts of run.sh (LIVE_PART), which CI runs side by side, play together what a run without LIVE_PART
# plays, each line once; every scenario is in the mouse, the touch and the WebGL2 pass, and every line of live_excluded.tsv is whole and in order; ci.yml starts every part;
# and `ci green` needs every job. It builds and starts nothing (JUI_WEB_LIST=1). Exit 0: all of it holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
ci="$root/.github/workflows/ci.yml"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail() { echo "parts_test: $*" >&2; exit 1; }
list() { env -u SCENARIOS -u JUI_WEB_TIMING -u JUI_WEB_STAGE_ONLY LIVE_PART="$1" JUI_WEB_LIST=1 JUI_WEB_CACHE="$work/cache" "$here/run.sh"; }

read -r -a parts <<< "$(sed -n 's/^parts="\(.*\)"$/\1/p' "$here/run.sh")"
[ "${#parts[@]}" -gt 1 ] || fail "run.sh names no parts"
list "" > "$work/full"
: > "$work/union"
for part in "${parts[@]}"; do
  list "$part" > "$work/$part"
  [ -s "$work/$part" ] || fail "part $part runs nothing"
  cat "$work/$part" >> "$work/union"
done
diff <(sort "$work/full") <(sort "$work/union") > "$work/diff" \
  || { cat "$work/diff" >&2; fail "the parts do not add up to the full run (<: in no part, >: in more than one)"; }

grep -F 'scenario_live.mjs' "$work/mouse" | grep '^node LIVE_TOUCH= JUI_WEBGL= ' > "$work/pass-mouse" || fail "no mouse pass"
grep -F 'scenario_live.mjs' "$work/touch" | grep '^node LIVE_TOUCH=1 JUI_WEBGL= ' > "$work/pass-touch" || fail "no touch pass"
grep -F 'scenario_live.mjs' "$work/webgl" | grep '^node LIVE_TOUCH= JUI_WEBGL=1 ' > "$work/pass-webgl" || fail "no WebGL2 pass"
for pass in mouse touch webgl; do
  tr ' ' '\n' < "$work/pass-$pass" > "$work/tokens-$pass"
done
while IFS= read -r path; do
  for pass in mouse touch; do
    grep -qxF "$path" "$work/tokens-$pass" || fail "${path#"$root"/} is not in the $pass pass"
  done
done < <(find "$root/scenarios" -name '*.jsonl')
# WebGL2: every package scenario on a pull request, everything in the nightly, which nightly.yml starts.
for path in "$root"/scenarios/packages/*.jsonl; do
  grep -qxF "$path" "$work/tokens-webgl" || fail "${path#"$root"/} is not in the webgl pass"
done
LIVE_ALL=1 list webgl | tr ' ' '\n' > "$work/tokens-all"
while IFS= read -r path; do
  grep -qxF "$path" "$work/tokens-all" || fail "${path#"$root"/} is not in the webgl pass of the nightly"
done < <(find "$root/scenarios" -name '*.jsonl')
grep -q 'LIVE_ALL: "1"' "$root/.github/workflows/nightly.yml" || fail "nightly.yml plays no WebGL2 pass over all scenarios"

# The shards that ci.yml starts play a live pass's scenarios together, each once.
read -r webgl_count count <<< "$(sed -n "s/^ *LIVE_SHARD: \${{ matrix.shard }}\/\${{ matrix.part == 'webgl' \&\& \([0-9]\) || \([0-9]\) }}$/\1 \2/p" "$ci")"
[ -n "$count" ] && [ "$webgl_count" -le "$count" ] || fail "ci.yml sets no LIVE_SHARD with a count for webgl and one for the other passes"
[ "$(sed -n 's/^ *shard: \[\(.*\)\]$/\1/p' "$ci" | tr -d ',')" = "$(seq -s ' ' "$count")" ] || fail "ci.yml starts other shards than 1 to $count"
# every shard the matrix has beyond WebGL2's count is left out for it, and no other
[ "$(sed -n 's/^ *- { part: \([a-z]*\), shard: \([0-9]\) }$/\1 \2/p' "$ci")" = "$(for ((k = webgl_count + 1; k <= count; k++)); do echo "webgl $k"; done)" ] \
  || fail "ci.yml does not exclude exactly the shards of webgl above $webgl_count"
scenarios() { grep -F 'scenario_live.mjs' | tr ' ' '\n' | grep '\.jsonl$' | sort; }
for pass in mouse touch webgl; do
  of="$count"
  [ "$pass" != webgl ] || of="$webgl_count"
  for shard in $(seq "$of"); do LIVE_SHARD="$shard/$of" list "$pass" | scenarios; done | sort > "$work/shards-$pass"
  scenarios < "$work/$pass" | diff - "$work/shards-$pass" > "$work/diff" \
    || { cat "$work/diff" >&2; fail "the shards of $pass do not add up to it (<: in no shard, >: in more than one)"; }
done

# live_excluded.tsv: every line names a scenario that exists, its passes, an issue and a reason, each scenario once.
table="$here/live_excluded.tsv"
[ "$(head -1 "$table")" = "$(printf 'scenario\tpasses\tissue\treason')" ] || fail "live_excluded.tsv: the first line is scenario, passes, issue, reason"
while IFS=$'\t' read -r scenario passes issue reason more; do
  [ -f "$root/scenarios/$scenario.jsonl" ] || fail "live_excluded.tsv: no scenarios/$scenario.jsonl"
  pass="(sometimes:)?(mouse|touch|webgl|webkit)"
  [[ "$passes" =~ ^(all|$pass(,$pass)*)$ ]] || fail "live_excluded.tsv: $scenario: passes is all or some of mouse,touch,webgl,webkit, each maybe sometimes:"
  [[ "$issue" =~ ^#[0-9]+$ ]] || fail "live_excluded.tsv: $scenario: the issue is #N"
  [ "${#reason}" -gt 9 ] && [ -z "$more" ] || fail "live_excluded.tsv: $scenario: four fields, the last says why the web does not play it"
done < <(tail -n +2 "$table")
# sorted, so that two pull requests that add a line each do not collide at the end of the file
tail -n +2 "$table" | LC_ALL=C sort -c 2> "$work/order" || fail "live_excluded.tsv: the lines are not sorted (LC_ALL=C sort): $(cat "$work/order")"
twice="$(tail -n +2 "$table" | cut -f1 | sort | uniq -d)"
[ -z "$twice" ] || fail "live_excluded.tsv: twice: $twice"

started="$( { sed -n 's/^ *part: \[\(.*\)\]$/\1/p' "$ci" | tr ', ' '\n\n'; sed -n 's/^ *LIVE_PART: \([a-z]*\)$/\1/p' "$ci"; } | grep . | sort)"
[ "$started" = "$(printf '%s\n' "${parts[@]}" | sort)" ] || fail "ci.yml starts the parts '$(echo $started)', run.sh has '${parts[*]}'"

needs=" $(sed -n '/^  ci-green:$/,$ s/^    needs: \[\(.*\)\]$/\1/p' "$ci" | tr -d ',') "
jobs="$(sed -n '/^jobs:$/,$ s/^  \([a-z0-9_-]*\):$/\1/p' "$ci")"
grep -qx web <<< "$jobs" || fail "ci.yml has no job web"
for job in $jobs; do
  case "$job" in ci-green | ledger) continue ;; esac
  [[ "$needs" == *" $job "* ]] || fail "job $job is not in the needs of ci green"
done
# live_seconds.tsv: what the shards are dealt out by.
while IFS=$'\t' read -r scenario seconds more; do
  [ -f "$root/scenarios/$scenario.jsonl" ] || fail "live_seconds.tsv: no scenarios/$scenario.jsonl"
  [[ "$seconds" =~ ^[0-9]+$ ]] && [ -z "$more" ] || fail "live_seconds.tsv: $scenario: two fields, the second whole seconds"
done < <(tail -n +2 "$here/live_seconds.tsv")
echo "parts_test: ${#parts[@]} parts play the $(wc -l < "$work/full") commands of the full run, each once"
