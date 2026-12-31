#!/usr/bin/env bash
# tools/facts_rules/check.sh LISTING OUT: two stages of the gate, semantic-suppressions and symbols, over the facts that the release build left.
# Exit 0: green; 1: red; 2: bad usage.
set -euo pipefail
export LC_ALL=C

here="$(cd "$(dirname "$0")" && pwd)"
plants='//tools/facts_rules/plants:'
libc_target='toolchains//:libc_symbols'
judge_target='jui//tools/facts_rules:judge'
platform='toolchains//:linux_release'
ctest_json='{"schema":1,"kind":"c_library","label":"gate//ctest:ctest","deps":[],"system_libs":[],"units":[]}'
library_json='{"schema":1,"kind":"c_third_party","label":"gate//third_party/tls_peer:tls_peer","deps":[],"units":[]}'

if [ "$#" -eq 1 ] && [ "$1" = --extra ]; then
  printf '%s\n%s\n' "$libc_target" "$judge_target"
  exit 0
fi

if [ "$#" -ne 2 ]; then
  echo "usage: check.sh LISTING OUT" >&2
  exit 2
fi

listing="$1"
out="$2"
red_lines=()
work="$(mktemp -d "${TMPDIR:-/tmp}/facts_rules.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT

finish() {
  local line
  for line in "${red_lines[@]}"; do
    printf 'FAIL %s\n' "$line"
  done
  if [ "${#red_lines[@]}" -gt 0 ]; then
    printf 'facts_rules: %d red\n' "${#red_lines[@]}"
    exit 1
  fi
  echo 'facts_rules: no finding of a rule that blocks, and every one of them sees its plant'
  exit 0
}

fail_red() {
  red_lines+=("$1")
  finish
}

command -v jq > /dev/null 2>&1 || fail_red 'jq is missing'
command -v awk > /dev/null 2>&1 || fail_red 'awk is missing'
[ -f "$listing" ] && [ -r "$listing" ] || fail_red "cannot read listing: $listing"
[ -f "$here/blocks.tsv" ] && [ -r "$here/blocks.tsv" ] || fail_red "cannot read $here/blocks.tsv"
[ -f "$here/policy.toml" ] && [ -r "$here/policy.toml" ] || fail_red "cannot read $here/policy.toml"

rm -rf -- "$out"
mkdir -p -- "$out/facts" || fail_red "cannot create $out/facts"
out="$(cd "$out" && pwd)"

run_buck2() {
  local dest="$1" err="$2"
  shift 2
  local bin="${BUCK2:-gate/tools/buck2}"
  if ! "$bin" "$@" > "$dest" 2> "$err"; then
    local tail_err
    tail_err="$(tail -c 2000 "$err" 2> /dev/null || true)"
    fail_red "no answer from $*: $tail_err"
  fi
}

load_blocks() {
  local err=""
  if ! awk -F'\t' '
    /^[[:space:]]*$/ || /^#/ { next }
    NF != 4 || $1 == "" || $2 == "" || $3 == "" { exit 2 }
    ($2 in seen) { exit 2 }
    { seen[$2] = 1; count++; print $1 "\t" $2 "\t" $3 }
    END { if (count == 0) exit 2 }
  ' "$here/blocks.tsv" > "$work/blocks.tsv"; then
    err='blocks.tsv: a row is not stage, rule, planted target and words, or a rule stands twice, or it is empty'
    fail_red "$err"
  fi
  jq -Rsc '
    split("\n") | map(select(length > 0) | split("\t") | {stage: .[0], rule: .[1], plant: .[2]})
  ' "$work/blocks.tsv" > "$work/blocks.json" || fail_red 'cannot parse blocks.tsv'
}

declare -A built=()
load_listing() {
  local line target path
  while IFS= read -r line || [ -n "$line" ]; do
    case "$line" in
      *' '*)
        target="${line%% *}"
        path="${line#* }"
        built["$target"]="$path"
        ;;
    esac
  done < "$listing"
}

require_one_json() {
  local path="$1"
  [ -r "$path" ] || { printf 'cannot read %s\n' "$path" > "$work/jq.err"; return 1; }
  jq -se 'length == 1' "$path" > /dev/null 2> "$work/jq.err"
}

lookup_target() {
  printf '%s' "${built[$1]:-}"
}

load_blocks
load_listing

libc="$(lookup_target "$libc_target")"
judge_dir="$(lookup_target "$judge_target")"
rigor=""
[ -z "$judge_dir" ] || rigor="$judge_dir/rigor"
[ -n "$libc" ] && [ -f "$libc" ] || fail_red "the build left no $libc_target"
[ -n "$rigor" ] && [ -f "$rigor" ] || fail_red "the build left no $judge_target"

run_buck2 "$work/cquery.out" "$work/cquery.err" \
  cquery --config-file .github/ci/local.buckconfig --target-platforms "$platform" 'kind("^c_facts$", //...)'
run_buck2 "$work/uquery.out" "$work/uquery.err" \
  uquery --config-file .github/ci/local.buckconfig --output-attribute '^(test|threads)$' 'kind("^ctest_results$", //...)'

awk '
  NF == 0 { next }
  {
    label = $1
    sub(/^jui\/\//, "//", label)
    if (length(label) <= 6 || substr(label, length(label) - 5) != "_facts") exit 2
    label = substr(label, 1, length(label) - 6)
    if (!(label in seen)) { seen[label] = 1; print label }
  }
' "$work/cquery.out" | sort > "$work/modules.txt" || fail_red 'cquery returned an invalid facts target'

mapfile -t modules < "$work/modules.txt"
missing=()
for label in "${modules[@]}"; do
  [ -n "$(lookup_target "jui${label}_facts")" ] || missing+=("$label")
done
if [ "${#modules[@]}" -eq 0 ] || [ "${#missing[@]}" -gt 0 ]; then
  shown="$(printf '%s\n' "${missing[@]:0:9}" | paste -sd ' ' -)"
  fail_red "the build left no facts of ${#missing[@]} of ${#modules[@]} modules: $shown"
fi

require_one_json "$work/uquery.out" || fail_red 'uquery did not return valid thread JSON'
jq '
  if type != "object" then error("uquery is not an object") else
    {declared: (reduce (to_entries[] | .value) as $node ({};
      .[($node.test | split(" ")[0] | sub("^jui//"; "//"))] = (
        if ($node.threads // false) == false or $node.threads == 0 or $node.threads == "" or $node.threads == [] or $node.threads == {}
        then false else true end
      )
    ))}
  end
' "$work/uquery.out" > "$out/threads.json" || fail_red 'uquery did not return valid thread JSON'

number=0
whole_targets=0
whole_units=0
: > "$work/labels.txt"
reaches_path=""

record_fact() {
  local label="$1" src="$2" count_target="$3"
  local dest units
  dest="$(printf '%s/facts/%05d.json' "$out" "$number")"
  if ! require_one_json "$src" || ! units="$(jq -er --arg want "$label" '
    if type != "object" or .label != $want or (.units | type) != "array"
    then error("invalid facts") else (.units | length) end
  ' "$src" 2> "$work/jq.err")"; then
    fail_red "$label: no facts: $(tr '\n' ' ' < "$work/jq.err")"
  fi
  cp -- "$src" "$dest" || fail_red "$label: cannot copy facts"
  printf '%s\n' "$label" >> "$work/labels.txt"
  if [ "$count_target" = yes ]; then
    whole_targets=$((whole_targets + 1))
    whole_units=$((whole_units + units))
  fi
  number=$((number + 1))
}

validate_batch() {
  local spec_file="$1" out_file="$2"
  local line label path
  while IFS=$'\t' read -r label path; do
    if ! require_one_json "$path" || ! jq -e --arg want "$label" '
      if type != "object" or .label != $want or (.units | type) != "array"
      then error("invalid facts") else (.units | length) end
    ' "$path" > "$work/one_units" 2> "$work/jq.err"; then
      fail_red "$label: no facts: $(tr '\n' ' ' < "$work/jq.err")"
    fi
    printf '%s\t%s\n' "$label" "$(cat "$work/one_units")" >> "$out_file"
  done < "$spec_file"
}

: > "$work/spec.tsv"
for label in "${modules[@]}"; do
  path="$(lookup_target "jui${label}_facts")"
  [ "$label" != "${plants}reaches" ] || reaches_path="$path"
  printf '%s\t%s\n' "$label" "$path" >> "$work/spec.tsv"
done

[ -n "$reaches_path" ] || fail_red 'the plant reaches has no facts'
require_one_json "$reaches_path" || fail_red "${plants}reaches: no facts: $(tr '\n' ' ' < "$work/jq.err")"

jq -c --arg fuz "${plants}fuzzer" --arg fdep "${plants}faults" \
      --arg bor "${plants}borrower" \
      --arg orp "${plants}orphan" --arg odep "${plants}nobody" '
  (. + {kind: "c_fuzz", deps: [$fdep], label: $fuz}),
  (. + {deps: ["gate//third_party/tls_peer:tls_peer"], label: $bor}),
  (. + {deps: [$odep], label: $orp})
' "$reaches_path" > "$work/made.jsonl" || fail_red 'cannot make derived plant facts'
sed -n '1p' "$work/made.jsonl" > "$work/fuzzer.json"
sed -n '2p' "$work/made.jsonl" > "$work/borrower.json"
sed -n '3p' "$work/made.jsonl" > "$work/orphan.json"
printf '%s\n' "$ctest_json" > "$work/ctest.json"
printf '%s\n' "$library_json" > "$work/library.json"

{
  printf '%s\t%s\n' "${plants}fuzzer" "$work/fuzzer.json"
  printf '%s\t%s\n' "${plants}borrower" "$work/borrower.json"
  printf '%s\t%s\n' "${plants}orphan" "$work/orphan.json"
  printf 'gate//ctest:ctest\t%s\n' "$work/ctest.json"
} >> "$work/spec.tsv"

: > "$work/units.tsv"
validate_batch "$work/spec.tsv" "$work/units.tsv"
record_fact 'gate//third_party/tls_peer:tls_peer' "$work/library.json" no

while IFS=$'\t' read -r label units; do
  path="$(lookup_target "jui${label}_facts")"
  case "$label" in
    "${plants}fuzzer") path="$work/fuzzer.json" ;;
    "${plants}borrower") path="$work/borrower.json" ;;
    "${plants}orphan") path="$work/orphan.json" ;;
    'gate//ctest:ctest') path="$work/ctest.json" ;;
  esac
  dest="$(printf '%s/facts/%05d.json' "$out" "$number")"
  cp -- "$path" "$dest" || fail_red "$label: cannot copy facts"
  printf '%s\n' "$label" >> "$work/labels.txt"
  whole_targets=$((whole_targets + 1))
  whole_units=$((whole_units + units))
  number=$((number + 1))
done < "$work/units.tsv"

cp -- "$here/policy.toml" "$out/policy.toml" || fail_red 'cannot copy policy.toml'
sed -nE 's/^\[module\."([^"]+)"\]$/\1/p' "$here/policy.toml" | sort -u > "$work/policy_named.txt"
sort -u "$work/labels.txt" > "$work/labels_sorted.txt"
while IFS= read -r label; do
  [[ "$label" == //* ]] || continue
  grep -qxF -- "$label" "$work/policy_named.txt" && continue
  printf '\n[module."%s"]\nexports = []\n' "$label" >> "$out/policy.toml"
done < "$work/labels_sorted.txt"

third_party_dir="$(cd gate/third_party 2> /dev/null && pwd || printf '%s/gate/third_party' "$PWD")"
base_inputs="$(jq -cn --arg facts "$out/facts" --arg policy "$out/policy.toml" --arg tp "$third_party_dir" \
  '{facts: $facts, policy: $policy, third_party: $tp}')"
sym_inputs="$(jq -cn --argjson base "$base_inputs" --arg libc "$libc" --arg threads "$out/threads.json" \
  '$base + {libc: $libc, libc_android: null, ram_budget: null, scopes: null, threads: $threads}')"

run_stage() {
  local stage="$1" inputs="$2"
  local manifest="$out/$stage.json" result="$out/$stage.result.json" log="$work/$stage.log"
  jq -cn --arg gate "$stage" --argjson inputs "$inputs" '{schema: 1, gate: $gate, inputs: $inputs}' > "$manifest"
  rm -f -- "$result"
  local code=0
  "$rigor" judge "$stage" --inputs "$manifest" --out "$result" > "$log" 2>&1 || code=$?
  if [ ! -f "$result" ] || [ ! -s "$result" ]; then
    fail_red "$stage: no judgement (exit $code): $(tail -c 2000 "$log" 2> /dev/null || true)"
  fi
  if ! require_one_json "$result" || ! jq -e '
    type == "object" and
    (.status == "PASS" or .status == "FAIL") and
    (.findings | type == "array") and
    (.metadata | type == "object") and
    (.metadata.targets | type == "number") and
    (.metadata.units | type == "number")
  ' "$result" > /dev/null 2> "$work/jq.err"; then
    fail_red "$stage: no judgement (exit $code, $(tr '\n' ' ' < "$work/jq.err")): $(tail -c 2000 "$log" 2> /dev/null || true)"
  fi
  local status
  status="$(jq -r '.status' "$result")"
  if ! { { [ "$status" = PASS ] && [ "$code" -eq 0 ]; } || { [ "$status" = FAIL ] && [ "$code" -eq 1 ]; }; }; then
    local sample
    sample="$(jq -c '.findings' "$result" | cut -c 1-2000)"
    fail_red "$stage: exit $code and status $status are no judgement: $sample"
  fi
  if ! jq -r --slurpfile blocks "$work/blocks.json" --arg stage "$stage" --arg plants "$plants" \
    --argjson whole_targets "$whole_targets" --argjson whole_units "$whole_units" '
    def flat: tostring | gsub("[\r\n]+"; " ");
    def where: (if (.target // "") != "" then .target elif (.module // "") != "" then .module else "" end) | flat;
    def valstr: (if type == "string" then . elif type == "boolean" then (if . then "True" else "False" end) elif . == null then "None" else tostring end) | flat;
    def is_meta: . == "rule" or . == "severity" or . == "target" or . == "module" or . == "file" or . == "line";
    def said:
      (if (.file // "") != "" then "\(.file | flat):\(.line // "" | flat)" else "" end) as $place |
      (to_entries | map(select(.key | is_meta | not) | "\(.key | flat)=\(.value | valstr)") | join(" ")) as $rest |
      "\(.rule | flat)\t\(where)\t\($place)\t\($rest)"[0:400];
    ($blocks[0] | map(select(.stage == $stage))) as $mine |
    (reduce $mine[] as $row ({}; .[$row.rule] = $row.plant)) as $mine_map |
    .findings as $findings |
    (reduce $findings[] as $item ({}; .[$item.rule | flat] = ((.[$item.rule | flat] // {}) + {($item | where): true}))) as $planted |
    ([$mine[] | select(($planted[.rule][($plants + .plant)] // false) | not)
      | "\(.rule | flat): does not name the planted fault \($plants)\(.plant | flat), so it does not look"]) as $missing_plants |
    [$findings[] | select((where | startswith($plants)) | not)] as $real |
    ([$real[] | select($mine_map[.rule] != null) | said]) as $blocked |
    (reduce ($real[] | select($mine_map[.rule] == null and (.severity // "") != "info")) as $item ({}; .[$item.rule | flat] = ((.[$item.rule | flat] // 0) + 1))) as $others_map |
    ($others_map | to_entries | sort_by(-.value, .key) | map("\(.key | flat) \(.value)") | join(", ")) as $counted |
    .metadata.targets as $seen_targets |
    .metadata.units as $seen_units |
    ($missing_plants + $blocked + (if $seen_targets != $whole_targets or $seen_units != $whole_units then
      ["\($stage): judged \($seen_targets) targets and \($seen_units) files of \($whole_targets) and \($whole_units)"] else [] end)) as $red |
    ("SUMMARY\t\($stage): \($seen_targets) targets and \($seen_units) files judged; \($mine | length) rules block, \($red | length) lines red; only counted: \(if $counted == "" then "none" else $counted end)"),
    ($red[] | "RED\t\(.)")
  ' "$result" > "$work/$stage.verdict"; then
    fail_red "$stage: cannot judge findings"
  fi
  local saw_summary=0
  while IFS= read -r entry; do
    if [ "$saw_summary" -eq 0 ] && [[ "$entry" == SUMMARY$'\t'* ]]; then
      saw_summary=1
      local summary="${entry#SUMMARY$'\t'}"
      echo "$summary"
      [ -z "${GITHUB_STEP_SUMMARY:-}" ] || printf -- '- %s\n' "$summary" >> "$GITHUB_STEP_SUMMARY"
    elif [[ "$entry" == RED$'\t'* ]]; then
      red_lines+=("${entry#RED$'\t'}")
    fi
  done < "$work/$stage.verdict"
}

run_stage semantic-suppressions "$base_inputs"
run_stage symbols "$sym_inputs"
finish
