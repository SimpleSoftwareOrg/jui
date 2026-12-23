#!/usr/bin/env bash
# tools/registry/check.sh [BASE [HEAD]]: checks shared number registries for duplicate values, renamed/renumbered entries,
# gaps filled and reorders between BASE and HEAD.
#   BASE  git ref or directory path (default: $BASE, else merge-base HEAD origin/main if present, else HEAD)
#   HEAD  git ref or directory path (default: $HEAD_REF, else the working tree)
# Checked sources:
#   records/records.tsv                      enum, code, op, kind
#   core/sdk/sdk.tsv                         all enum groups (shift/mask metadata allowed to share values; trailing count checked)
#   tools/scenario/invariants/invariants.h   enum values (excluding *_cap and *_count capacities)
#   icons/icons.h + icons/src/names.c        icon indexes, UTF-8 codepoints, icons_count
#   tools/fonts/chunks/icons.tsv             must match icons/src/names.c when present
# Exit 0: valid; 1: a collision, meaning change, gap fill, reorder, or mismatch; 2: usage or parse error.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
root="$(git -C "$here" rev-parse --show-toplevel)"
resolve_arg() {
  local arg="$1"
  if [ -z "$arg" ]; then
    echo ""
  elif [ -d "$arg" ]; then
    (cd "$arg" && pwd)
  else
    echo "$arg"
  fi
}
if [ "$#" -ge 1 ]; then
  base="$(resolve_arg "$1")"
  head_src="$(resolve_arg "${2:-}")"
elif [ -n "${BASE:-}" ]; then
  base="$(resolve_arg "$BASE")"
  head_src="$(resolve_arg "${HEAD_REF:-}")"
elif git -C "$root" rev-parse --verify origin/main >/dev/null 2>&1; then
  base="$(git -C "$root" merge-base HEAD origin/main)"
  head_src="$(resolve_arg "")"
elif git -C "$root" rev-parse --verify HEAD >/dev/null 2>&1; then
  base="HEAD"
  head_src="$(resolve_arg "")"
else
  base=""
  head_src=""
fi
for ref in "$base" "$head_src"; do
  if [ -n "$ref" ] && [ ! -d "$ref" ] && ! git -C "$root" rev-parse -q --verify "$ref^{commit}" >/dev/null; then
    echo "registry: $ref is neither a directory nor a commit of this clone (fetch it first)" >&2
    exit 2
  fi
done
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
read_src() {
  local source="$1" rel="$2" out="$3"
  if [ -z "$source" ]; then
    [ -f "$root/$rel" ] || return 1
    cp "$root/$rel" "$out"
  elif [ -d "$source" ]; then
    [ -f "$source/$rel" ] || return 1
    cp "$source/$rel" "$out"
  else
    git -C "$root" show "$source:$rel" > "$out" 2>/dev/null || return 1
  fi
}
dump_tree() {
  local source="$1" out="$2" tag="$3"
  local tmp="$work/$tag"
  local first_cp="57344"
  local expected_count=""
  mkdir -p "$tmp"
  : > "$out"
  if read_src "$source" "records/records.tsv" "$tmp/records.tsv"; then
    awk -v mode="records" -v src="records/records.tsv" -f "$here/extract.awk" "$tmp/records.tsv" >> "$out"
  fi
  if read_src "$source" "core/sdk/sdk.tsv" "$tmp/sdk.tsv"; then
    awk -v mode="sdk" -v src="core/sdk/sdk.tsv" -f "$here/extract.awk" "$tmp/sdk.tsv" >> "$out"
  fi
  if read_src "$source" "tools/scenario/invariants/invariants.h" "$tmp/invariants.h"; then
    awk -v mode="invariants" -v src="tools/scenario/invariants/invariants.h" -f "$here/extract.awk" "$tmp/invariants.h" >> "$out"
  fi
  if read_src "$source" "icons/icons.h" "$tmp/icons.h"; then
    awk -v mode="icons_h" -v src="icons/icons.h" -f "$here/extract.awk" "$tmp/icons.h" > "$tmp/icons_h.out"
    while IFS= read -r line; do
      IFS=$'\t' read -r col1 col2 col3 _ <<< "$line"
      if [ "$col1" = "meta" ] && [ "$col2" = "icons_first_codepoint" ]; then
        first_cp="$col3"
      elif [ "$col1" = "meta" ] && [ "$col2" = "icons_count" ]; then
        expected_count="$col3"
      else
        printf '%s\n' "$line" >> "$out"
      fi
    done < "$tmp/icons_h.out"
  fi
  if read_src "$source" "icons/src/names.c" "$tmp/names.c"; then
    awk -v mode="icons_c" -v src="icons/src/names.c" -v first_cp="$first_cp" -v expected_count="$expected_count" \
      -f "$here/extract.awk" "$tmp/names.c" >> "$out"
  fi
  if read_src "$source" "tools/fonts/chunks/icons.tsv" "$tmp/icons.tsv"; then
    awk -v mode="icons_tsv" -v src="tools/fonts/chunks/icons.tsv" -v first_cp="$first_cp" \
      -f "$here/extract.awk" "$tmp/icons.tsv" >> "$out"
  fi
}
dump_tree "$head_src" "$work/head.tsv" "head"
if [ -n "$base" ]; then
  dump_tree "$base" "$work/base.tsv" "base"
else
  : > "$work/base.tsv"
fi
awk -f "$here/verify.awk" side_file="base" "$work/base.tsv" side_file="head" "$work/head.tsv"
groups="$(awk -F '\t' '!($1 in seen) { seen[$1] = 1; n++ } END { print n + 0 }' "$work/head.tsv")"
entries="$(wc -l < "$work/head.tsv" | tr -d ' ')"
echo "registry: ${groups} groups, ${entries} entries ok"
