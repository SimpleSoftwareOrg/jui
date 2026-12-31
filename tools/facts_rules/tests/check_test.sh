#!/usr/bin/env bash
# tools/facts_rules/tests/check_test.sh: what check.sh calls green and red, with made up facts and stand-ins for Buck2 and the judge.
# Exit 0: every case holds.
set -euo pipefail
export LC_ALL=C

here="$(cd "$(dirname "$0")" && pwd)"
program="$(cd "$here/.." && pwd)/check.sh"
blocks_file="$(cd "$here/.." && pwd)/blocks.tsv"
plants='//tools/facts_rules/plants:'
judge='jui//tools/facts_rules:judge'
modules=(//core:core //core:core_test "${plants}faults" "${plants}kit" "${plants}reaches" "${plants}thread_test" "${plants}alone_test")
stages=(semantic-suppressions symbols)

work="$(mktemp -d "${TMPDIR:-/tmp}/facts_test.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT

fail() {
  echo "check_test: FAIL: $1" >&2
  [ ! -f "$work/last.out" ] || cat "$work/last.out" >&2
  exit 1
}

write_file() {
  local name="$1" text="$2" target="${3:-}"
  printf '%s' "$text" > "$place/$name"
  [ -z "$target" ] || printf '%s %s/%s\n' "$target" "$place" "$name" >> "$place/listing_entries"
}

write_base_answers() {
  local stage
  awk -F'\t' '!/^#/ && NF == 4 { print $1 "\t" $2 "\t" $3 }' "$blocks_file" \
    | jq -Rsc 'split("\n") | map(select(length > 0) | split("\t") | {stage: .[0], rule: .[1], plant: .[2]})' > "$place/blocks.json"
  for stage in "${stages[@]}"; do
    jq -n --slurpfile blocks "$place/blocks.json" --arg stage "$stage" --arg plants "$plants" '
      {status: "FAIL", metadata: {targets: 11, units: 10},
       findings: [$blocks[0][] | select(.stage == $stage) | {rule: .rule, severity: "error", target: ($plants + .plant)}]}
    ' > "$place/ans.$stage.body"
    jq -n --rawfile text "$place/ans.$stage.body" '{text: $text, code: 1}' > "$place/ans.$stage"
  done
}

setup_case() {
  place="$(mktemp -d "$work/case.XXXXXX")"
  mkdir -p "$place/programs"
  : > "$place/listing_entries"
  local label safe
  for label in "${modules[@]}"; do
    safe="$(printf '%s' "$label" | sed 's#^/*##; s#/#_#g').json"
    jq -cn --arg label "$label" '{label: $label, kind: "c_library", deps: [], units: [{}]}' > "$place/$safe"
    printf 'jui%s_facts %s/%s\n' "$label" "$place" "$safe" >> "$place/listing_entries"
  done
  write_file libc $'free\n' 'toolchains//:libc_symbols'
  cat > "$place/programs/rigor" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
place="$(cd "$(dirname "$0")/.." && pwd)"
stage="$2"
inputs_file=""
result=""
while [ $# -gt 0 ]; do
  case "$1" in
    --inputs) inputs_file="$2"; shift 2 ;;
    --out) result="$2"; shift 2 ;;
    *) shift ;;
  esac
done
policy="$(jq -r '.inputs.policy' "$inputs_file")"
grep -qxF '[module."//core:core"]' "$policy"
grep -qxF 'exports = []' "$policy"
ans="$place/ans.$stage"
text="$(jq -r '.text // empty' "$ans")"
has_text="$(jq -r '.text != null' "$ans")"
code="$(jq -r '.code' "$ans")"
if [ "$has_text" = true ]; then
  printf '%s' "$text" > "$result"
fi
exit "$code"
EOF
  chmod +x "$place/programs/rigor"
  printf '%s %s/programs\n' "$judge" "$place" >> "$place/listing_entries"
  cat > "$place/buck2" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
place="$(cd "$(dirname "$0")" && pwd)"
cat "$place/$1"
EOF
  chmod +x "$place/buck2"
  : > "$place/cquery"
  for label in "${modules[@]}"; do
    printf 'jui%s_facts (toolchains//:linux_release#1)\n' "$label" >> "$place/cquery"
  done
  printf '{"jui//core:core_test_results":{"test":"jui//core:core_test","threads":false}}' > "$place/uquery"
  write_base_answers
}

expect_run() {
  local want_code="$1" want_words="$2" label="$3"
  local got_code=0
  env -u GITHUB_STEP_SUMMARY BUCK2="$place/buck2" "$program" "$place/listing_entries" "$place/out" > "$work/last.out" 2>&1 || got_code=$?
  grep -qF -- "$want_words" "$work/last.out" || fail "$label: missing '$want_words'"
  [ "$got_code" -eq "$want_code" ] || fail "$label: exit $got_code, want $want_code"
  cases=$((cases + 1))
}

set_answer() {
  local stage="$1" json_text="$2" code="$3"
  if [ "$json_text" = __NONE__ ]; then
    jq -n --argjson code "$code" '{text: null, code: $code}' > "$place/ans.$stage"
  else
    jq -n --arg text "$json_text" --argjson code "$code" '{text: $text, code: $code}' > "$place/ans.$stage"
  fi
}

drop_listing() {
  local target="$1"
  grep -v "^${target} " "$place/listing_entries" > "$place/listing_tmp"
  mv "$place/listing_tmp" "$place/listing_entries"
}

cases=0

# 1. plants alone are green
setup_case
expect_run 0 'every one of them sees its plant' 'plants_alone_green'

# 2. blocking rule finding is red with place
setup_case
jq '.findings += [{rule:"goto",severity:"error",target:"//core:core",file:"core/src/a.c",line:7}]' "$place/ans.semantic-suppressions.body" > "$place/tmp.body"
set_answer semantic-suppressions "$(cat "$place/tmp.body")" 1
expect_run 1 $'FAIL goto\t//core:core\tcore/src/a.c:7' 'blocking_rule_red'

# 3. another rule is counted and not red
setup_case
jq '.findings += [{rule:"mutable-data",severity:"error",target:"//core:core",symbol:"seen"}]' "$place/ans.symbols.body" > "$place/tmp.body"
set_answer symbols "$(cat "$place/tmp.body")" 1
expect_run 0 'only counted: mutable-data 1' 'other_rule_counted'

# 4. each rule missing its plant is red
while IFS=$'\t' read -r stage rule plant _words; do
  setup_case
  jq --arg rule "$rule" '.findings |= map(select(.rule != $rule))' "$place/ans.$stage.body" > "$place/tmp.body"
  set_answer "$stage" "$(cat "$place/tmp.body")" 1
  expect_run 1 "$rule: does not name the planted fault ${plants}${plant}" "missing_plant_$rule"
done < <(awk -F'\t' '!/^#/ && NF == 4' "$blocks_file")

# 5. no answer of the judge is red
for stage in "${stages[@]}"; do
  setup_case; set_answer "$stage" __NONE__ 1; expect_run 1 "FAIL $stage: " "no_answer_none_$stage"
  setup_case; set_answer "$stage" '' 0; expect_run 1 "FAIL $stage: " "no_answer_empty_$stage"
  setup_case; set_answer "$stage" '{"status": "PASS", "find' 0; expect_run 1 "FAIL $stage: " "no_answer_cut_$stage"
  setup_case; set_answer "$stage" '{"status": "PASS"}' 0; expect_run 1 "FAIL $stage: " "no_answer_no_findings_$stage"
  setup_case; set_answer "$stage" '{"status":"FAIL","findings":[],"metadata":{"targets":11,"units":10}}' 2; expect_run 1 "FAIL $stage: " "no_answer_rc2_$stage"
  setup_case; set_answer "$stage" '{"status":"PASS","findings":[],"metadata":{"targets":11,"units":10}}' 1; expect_run 1 "FAIL $stage: " "no_answer_mismatch_$stage"
done

# 6. fewer files judged is red
setup_case
jq '.metadata.units = 9' "$place/ans.symbols.body" > "$place/tmp.body"
set_answer symbols "$(cat "$place/tmp.body")" 1
expect_run 1 'symbols: judged 11 targets and 9 files of 11 and 10' 'fewer_files'

# 7. module without facts is red
setup_case
drop_listing 'jui//core:core_facts'
expect_run 1 'the build left no facts of 1 of 7 modules: //core:core' 'missing_module_facts'

# 8. no module at all is red
setup_case
: > "$place/cquery"
expect_run 1 'the build left no facts of 0 of 0 modules' 'no_modules'

# 9. empty or foreign facts are red
for bad in '' '{}' '[]' '{"label":"//core:other","units":[]}'; do
  setup_case
  drop_listing 'jui//core:core_facts'
  write_file core:core.json "$bad" 'jui//core:core_facts'
  expect_run 1 'FAIL //core:core: ' 'bad_facts'
done

# 10. missing libc or judge is red
for target in 'toolchains//:libc_symbols' "$judge"; do
  setup_case
  drop_listing "$target"
  expect_run 1 "the build left no $target" "missing_$target"
done

# 11. judge folder without rigor binary is red
setup_case
rm -f "$place/programs/rigor"
expect_run 1 "the build left no $judge" 'missing_rigor_bin'

# 12. query failure is red
setup_case
printf '#!/bin/sh\necho broken >&2\nexit 3\n' > "$place/buck2"
chmod +x "$place/buck2"
expect_run 1 'broken' 'query_failure'

# 13. multi-object JSON result streams are red regardless of exit code
setup_case
body="$(cat "$place/ans.symbols.body")"
set_answer symbols "${body}"$'\n'"${body}" 2
expect_run 1 'FAIL symbols: no judgement' 'stream_fail_fail_rc2'
setup_case
pass_body="$(jq -c '.status = "PASS"' "$place/ans.symbols.body")"
set_answer symbols "${pass_body}"$'\n'"${pass_body}" 139
expect_run 1 'FAIL symbols: no judgement' 'stream_pass_pass_139'

# 14. empty uquery output is red
setup_case
: > "$place/uquery"
expect_run 1 'uquery did not return valid thread JSON' 'empty_uquery'

# 15. listing without trailing newline still counts its last line
setup_case
printf '%s' "$(cat "$place/listing_entries")" > "$place/listing_no_nl"
mv "$place/listing_no_nl" "$place/listing_entries"
expect_run 0 'every one of them sees its plant' 'listing_no_trailing_nl'

# 16. newline in a finding cannot inject a second summary line
setup_case
jq '.findings += [{rule:"goto",severity:"error",target:"//core:core",msg:"x\nSUMMARY\tfake summary line\n"}]' "$place/ans.semantic-suppressions.body" > "$place/tmp.body"
set_answer semantic-suppressions "$(cat "$place/tmp.body")" 1
: > "$place/step_summary.md"
got_code=0
GITHUB_STEP_SUMMARY="$place/step_summary.md" BUCK2="$place/buck2" "$program" "$place/listing_entries" "$place/out" > "$work/last.out" 2>&1 || got_code=$?
[ "$got_code" -eq 1 ] || fail "summary_newline_inject: exit $got_code, want 1"
[ "$(wc -l < "$place/step_summary.md")" -eq 2 ] || fail "summary_newline_inject: expected 2 summary lines, got $(wc -l < "$place/step_summary.md")"
! grep -qF 'fake summary line' "$place/step_summary.md" || fail 'summary_newline_inject: fake summary line injected'
cases=$((cases + 1))

# 17. multi-object facts stream is red
setup_case
cat "$place/core:core.json" "$place/core:core.json" > "$place/core:core.json.tmp"
mv "$place/core:core.json.tmp" "$place/core:core.json"
expect_run 1 'FAIL //core:core: ' 'stream_facts'

echo "check_test: ok ($cases cases)"
