#!/usr/bin/env bash
# tools/registry/tests/check_test.sh: tests tools/registry/check.sh on duplicate values, renumbered names, reassigned numbers,
# removals, gaps filled, reorders, count sentinel rules, icon mismatches, git refs, and valid appends across every registered source.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
root="$(git -C "$here" rev-parse --show-toplevel)"
check="$root/tools/registry/check.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
cases=0
ok() { echo "ok   $1"; cases=$((cases + 1)); }
bad() { echo "FAIL $1" >&2; failures=$((failures + 1)); cases=$((cases + 1)); }
files="$here/files"
copy_tree() {
  local dst="$work/$1"
  mkdir -p "$dst/records" "$dst/core/sdk" "$dst/tools/scenario/invariants" "$dst/icons/src" "$dst/tools/fonts/chunks"
  cp "$files/records.tsv" "$dst/records/records.tsv"
  cp "$files/sdk.tsv" "$dst/core/sdk/sdk.tsv"
  cp "$files/invariants.h.txt" "$dst/tools/scenario/invariants/invariants.h"
  cp "$files/icons.h.txt" "$dst/icons/icons.h"
  cp "$files/names.c.txt" "$dst/icons/src/names.c"
  cp "$files/icons.tsv" "$dst/tools/fonts/chunks/icons.tsv"
}
expect_pass() {
  local name="$1"
  shift
  if "$@" > "$work/out.txt" 2> "$work/err.txt"; then
    ok "$name"
  else
    bad "$name: expected pass, got: $(tr '\n' ' ' < "$work/err.txt")"
  fi
}
expect_fail() {
  local name="$1"
  local pattern="$2"
  shift 2
  if "$@" > "$work/out.txt" 2> "$work/err.txt"; then
    bad "$name: expected failure matching '$pattern', but passed"
  elif grep -qE "$pattern" "$work/err.txt"; then
    ok "$name"
  else
    bad "$name: failed with unexpected message: $(tr '\n' ' ' < "$work/err.txt")"
  fi
}

expect_pass "real repository passes" "$check"
copy_tree base
expect_pass "identical base and head pass" "$check" "$work/base" "$work/base"

copy_tree dup_sdk_event
sed -i 's/^enum\tsdk_event\tcount\t12$/enum\tsdk_event\tother\t10\nenum\tsdk_event\tcount\t13/' "$work/dup_sdk_event/core/sdk/sdk.tsv"
expect_fail "duplicate sdk_event value" "duplicate value 10 in sdk\.sdk_event" "$check" "$work/base" "$work/dup_sdk_event"

copy_tree dup_records_enum
sed -i 's/^enum\trole\tserver\t4$/enum\trole\tserver\t4\nenum\trole\textra\t2/' "$work/dup_records_enum/records/records.tsv"
expect_fail "duplicate records enum value" "duplicate value 2 in records\.enum\.role" "$check" "$work/base" "$work/dup_records_enum"

copy_tree dup_records_kind
printf '\nkind\tother\t10\tany\n' >> "$work/dup_records_kind/records/records.tsv"
expect_fail "duplicate records kind value" "duplicate value 10 in records\.kind" "$check" "$work/base" "$work/dup_records_kind"

copy_tree dup_invariant
sed -i 's/^    invariant_sparse = 8,$/    invariant_sparse = 8,\n    invariant_extra = 8,/' "$work/dup_invariant/tools/scenario/invariants/invariants.h"
expect_fail "duplicate invariant value" "duplicate value 8 in invariants\.enum" "$check" "$work/base" "$work/dup_invariant"

copy_tree dup_icon_cp
sed -i 's/{"close", 5, {0xEE, 0x80, 0x81}}/{"close", 5, {0xEE, 0x80, 0x82}}/' "$work/dup_icon_cp/icons/src/names.c"
expect_fail "duplicate icon UTF-8 codepoint" "encodes U\+E002, expected U\+E001" "$check" "$work/base" "$work/dup_icon_cp"

copy_tree dup_sdk_meta_collision
sed -i 's/^enum\tsdk_editor\tlimit_shift\t16$/enum\tsdk_editor\tbad\t16\nenum\tsdk_editor\tlimit_shift\t16/' "$work/dup_sdk_meta_collision/core/sdk/sdk.tsv"
expect_fail "non-meta collides with sdk_editor own_keys" "duplicate value 16 in sdk\.sdk_editor" "$check" "$work/base" "$work/dup_sdk_meta_collision"

copy_tree renum_sdk_role
sed -i 's/^enum\tsdk_role\tbutton\t2$/enum\tsdk_role\tbutton\t99/' "$work/renum_sdk_role/core/sdk/sdk.tsv"
expect_fail "renumbered sdk_role name" "renumbered button in sdk\.sdk_role: 2 -> 99" "$check" "$work/base" "$work/renum_sdk_role"

copy_tree renum_sdk_meta
sed -i 's/^enum\tsdk_editor\tlimit_shift\t16$/enum\tsdk_editor\tlimit_shift\t17/' "$work/renum_sdk_meta/core/sdk/sdk.tsv"
expect_fail "renumbered shift metadata" "renumbered limit_shift in sdk\.sdk_editor: 16 -> 17" "$check" "$work/base" "$work/renum_sdk_meta"

copy_tree renum_record_kind
sed -i 's/^kind\troute\t24\tplatform$/kind\troute\t99\tplatform/' "$work/renum_record_kind/records/records.tsv"
expect_fail "renumbered record kind" "renumbered route in records\.kind: 24 -> 99" "$check" "$work/base" "$work/renum_record_kind"

copy_tree renum_invariant
sed -i 's/^    invariant_reach = 4,$/    invariant_reach = 16,/' "$work/renum_invariant/tools/scenario/invariants/invariants.h"
expect_fail "renumbered invariant" "renumbered invariant_reach in invariants\.enum: 4 -> 16" "$check" "$work/base" "$work/renum_invariant"

copy_tree renum_icon_fallback
sed -i 's/icons_fallback = 1/icons_fallback = 2/' "$work/renum_icon_fallback/icons/icons.h"
expect_fail "renumbered icons_fallback" "renumbered icons_fallback in icons\.limits: 1 -> 2" "$check" "$work/base" "$work/renum_icon_fallback"

copy_tree renum_icon_base
sed -i 's/icons_first_codepoint = 0xE000/icons_first_codepoint = 0xE100/' "$work/renum_icon_base/icons/icons.h"
expect_fail "changed icons_first_codepoint" "encodes U\+E000, expected U\+E100" "$check" "$work/base" "$work/renum_icon_base"

copy_tree meaning_sdk_role
sed -i 's/^enum\tsdk_role\tbutton\t2$/enum\tsdk_role\tpressable\t2/' "$work/meaning_sdk_role/core/sdk/sdk.tsv"
expect_fail "sdk_role value changed meaning" "value 2 in sdk\.sdk_role changed meaning: button -> pressable" "$check" "$work/base" "$work/meaning_sdk_role"

copy_tree meaning_records_enum
sed -i 's/^enum\trole\trender\t2$/enum\trole\tdraw\t2/' "$work/meaning_records_enum/records/records.tsv"
expect_fail "records enum value changed meaning" "value 2 in records\.enum\.role changed meaning: render -> draw" "$check" "$work/base" "$work/meaning_records_enum"

copy_tree meaning_icon
sed -i 's/"moreVert"/"chevron"/' "$work/meaning_icon/icons/src/names.c"
sed -i 's/\tmoreVert\t/\tchevron\t/' "$work/meaning_icon/tools/fonts/chunks/icons.tsv"
expect_fail "icon index changed meaning" "value 2 in icons changed meaning: moreVert -> chevron" "$check" "$work/base" "$work/meaning_icon"

copy_tree removed_sdk_event
sed -i '/^enum\tsdk_event\tdrag\t10$/d' "$work/removed_sdk_event/core/sdk/sdk.tsv"
expect_fail "removed sdk_event" "removed drag=10 in sdk\.sdk_event" "$check" "$work/base" "$work/removed_sdk_event"

copy_tree gap_sdk_slot
sed -i 's/^enum\tsdk_slot\tcount\t16$/enum\tsdk_slot\tmiddle\t5\nenum\tsdk_slot\tcount\t16/' "$work/gap_sdk_slot/core/sdk/sdk.tsv"
expect_fail "gap filled in sdk_slot" "gap filled or out-of-order append in sdk\.sdk_slot: middle=5" "$check" "$work/base" "$work/gap_sdk_slot"

copy_tree gap_invariant
sed -i 's/^    invariant_sparse = 8,$/    invariant_sparse = 8,\n    invariant_gap = 3,/' "$work/gap_invariant/tools/scenario/invariants/invariants.h"
expect_fail "gap filled in invariants" "gap filled or out-of-order append in invariants\.enum: invariant_gap=3" "$check" "$work/base" "$work/gap_invariant"

copy_tree gap_sdk_ref_up
sed -i 's/^enum\tsdk_ref\tlog\t248$/enum\tsdk_ref\tlog\t248\nenum\tsdk_ref\thigh\t255/' "$work/gap_sdk_ref_up/core/sdk/sdk.tsv"
expect_fail "wrong end append in downward sdk_ref" "gap filled or out-of-order append in sdk\.sdk_ref: high=255" "$check" "$work/base" "$work/gap_sdk_ref_up"

copy_tree reorder_sdk_event
awk -F '\t' '
  $1=="enum" && $2=="sdk_event" && $3=="press" { next }
  $1=="enum" && $2=="sdk_event" && $3=="release" { print "enum\tsdk_event\trelease\t1\nenum\tsdk_event\tpress\t0"; next }
  { print }
' "$work/base/core/sdk/sdk.tsv" > "$work/reorder_sdk_event/core/sdk/sdk.tsv"
expect_fail "reordered sdk_event" "reordered or inserted before end in sdk\.sdk_event" "$check" "$work/base" "$work/reorder_sdk_event"

copy_tree insert_before_end_slot
sed -i 's/^enum\tsdk_slot\tweight\t7$/enum\tsdk_slot\tearly\t8\nenum\tsdk_slot\tweight\t7/' "$work/insert_before_end_slot/core/sdk/sdk.tsv"
expect_fail "inserted before end in sdk_slot" "reordered or inserted before end in sdk\.sdk_slot" "$check" "$work/base" "$work/insert_before_end_slot"

copy_tree reorder_invariant
awk '
  /^    invariant_touch = 1,$/ { next }
  /^    invariant_phone = 2,$/ { print "    invariant_phone = 2,\n    invariant_touch = 1,"; next }
  { print }
' "$work/base/tools/scenario/invariants/invariants.h" > "$work/reorder_invariant/tools/scenario/invariants/invariants.h"
expect_fail "reordered invariant" "reordered or inserted before end in invariants\.enum" "$check" "$work/base" "$work/reorder_invariant"

copy_tree count_not_bumped
sed -i 's/^enum\tsdk_event\tcount\t12$/enum\tsdk_event\thover\t12\nenum\tsdk_event\tcount\t12/' "$work/count_not_bumped/core/sdk/sdk.tsv"
expect_fail "sdk_event count sentinel not bumped" "count sentinel 12 in sdk\.sdk_event is not above maximum value 12" "$check" "$work/base" "$work/count_not_bumped"

copy_tree count_bumped_alone
sed -i 's/^enum\tsdk_event\tcount\t12$/enum\tsdk_event\tcount\t13/' "$work/count_bumped_alone/core/sdk/sdk.tsv"
expect_fail "sdk_event count bumped without append" "count sentinel in sdk\.sdk_event is 13, expected 12" "$check" "$work/base" "$work/count_bumped_alone"

copy_tree count_slot_changed
sed -i 's/^enum\tsdk_slot\tcount\t16$/enum\tsdk_slot\tcount\t17/' "$work/count_slot_changed/core/sdk/sdk.tsv"
expect_fail "fixed sdk_slot count changed" "count sentinel changed in sdk\.sdk_slot: 16 -> 17" "$check" "$work/base" "$work/count_slot_changed"

copy_tree count_removed
sed -i '/^enum\tsdk_event\tcount\t12$/d' "$work/count_removed/core/sdk/sdk.tsv"
expect_fail "sdk_event count removed" "count sentinel removed in sdk\.sdk_event" "$check" "$work/base" "$work/count_removed"

copy_tree valid_append_all
sed -i 's/^enum\tsdk_event\tcount\t12$/enum\tsdk_event\thover\t12\nenum\tsdk_event\tcount\t13/' "$work/valid_append_all/core/sdk/sdk.tsv"
sed -i 's/^enum\tsdk_slot\tcount\t16$/enum\tsdk_slot\textra\t8\nenum\tsdk_slot\tcount\t16/' "$work/valid_append_all/core/sdk/sdk.tsv"
sed -i 's/^enum\tsdk_role\tlog\t37$/enum\tsdk_role\tlog\t37\nenum\tsdk_role\tbanner\t38/' "$work/valid_append_all/core/sdk/sdk.tsv"
sed -i 's/^enum\tsdk_ref\tlog\t248$/enum\tsdk_ref\tlog\t248\nenum\tsdk_ref\textra\t247/' "$work/valid_append_all/core/sdk/sdk.tsv"
sed -i 's/^enum\trole\tserver\t4$/enum\trole\tserver\t4\nenum\trole\ttool\t5/' "$work/valid_append_all/records/records.tsv"
printf '\nkind\tping\t26\tany\n' >> "$work/valid_append_all/records/records.tsv"
sed -i 's/^    invariant_sparse = 8,$/    invariant_sparse = 8,\n    invariant_extra = 16,/' "$work/valid_append_all/tools/scenario/invariants/invariants.h"
sed -i 's/icons_count = 3/icons_count = 4/' "$work/valid_append_all/icons/icons.h"
sed -i 's/^};$/    {"newIcon", 7, {0xEE, 0x80, 0x83}},\n};/' "$work/valid_append_all/icons/src/names.c"
printf '3\tnewIcon\tnew_icon\tE003\n' >> "$work/valid_append_all/tools/fonts/chunks/icons.tsv"
expect_pass "valid appends across all sources" "$check" "$work/base" "$work/valid_append_all"

copy_tree icon_count_stale
sed -i 's/^};$/    {"newIcon", 7, {0xEE, 0x80, 0x83}},\n};/' "$work/icon_count_stale/icons/src/names.c"
printf '3\tnewIcon\tnew_icon\tE003\n' >> "$work/icon_count_stale/tools/fonts/chunks/icons.tsv"
expect_fail "icon appended without icons_count bump" "found 4 icons, but icons_count is 3" "$check" "$work/base" "$work/icon_count_stale"

copy_tree icon_tsv_stale
sed -i 's/icons_count = 3/icons_count = 4/' "$work/icon_tsv_stale/icons/icons.h"
sed -i 's/^};$/    {"newIcon", 7, {0xEE, 0x80, 0x83}},\n};/' "$work/icon_tsv_stale/icons/src/names.c"
expect_fail "icon appended without icons.tsv update" "icons count mismatch" "$check" "$work/base" "$work/icon_tsv_stale"

for source in records/records.tsv core/sdk/sdk.tsv tools/scenario/invariants/invariants.h icons/icons.h icons/src/names.c tools/fonts/chunks/icons.tsv; do
  name="$(basename "$source")"
  copy_tree "missing_$name"
  rm "$work/missing_$name/$source"
  expect_fail "$source missing in head" "$source is missing" "$check" "$work/base" "$work/missing_$name"
  copy_tree "empty_$name"
  : > "$work/empty_$name/$source"
  expect_fail "$source with nothing to read" "$source: (no entry read|found 0 icons)" "$check" "$work/base" "$work/empty_$name"
done

expect_fail "a base that is not here is no pass" "neither a directory nor a commit" "$check" 0000000000000000000000000000000000000001
status=0
"$check" no-such-ref > /dev/null 2>&1 || status=$?
if [ "$status" = 2 ]; then ok "an unknown base exits 2"; else bad "an unknown base exited $status, not 2"; fi

for name in names_base names_gone names_kept; do
  copy_tree "$name"
  mkdir -p "$work/$name/catalogs"
  printf 'c\tCard\tcomponent\t-\t\nc\tCard.title\tstring\t-\t\n' > "$work/$name/catalogs/names.tsv"
  : > "$work/$name/catalogs/breaks.tsv"
done
printf 'c\tCard\tcomponent\t-\t\n' > "$work/names_gone/catalogs/names.tsv"
expect_pass "the same names pass" "$check" "$work/names_base" "$work/names_kept"
expect_fail "a name that is gone" "Card.title: gone" "$check" "$work/names_base" "$work/names_gone"
rm "$work/names_gone/catalogs/names.tsv"
expect_fail "a list of names that is gone" "names.tsv is missing" "$check" "$work/names_base" "$work/names_gone"

git_ok="$(git -C "$root" rev-parse HEAD)"
expect_pass "git ref vs working tree passes" "$check" "$git_ok"

echo "check_test: ${cases} cases, ${failures} failed"
[ "$failures" = 0 ]
