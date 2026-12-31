#!/usr/bin/env bash
# tools/catalog/names.sh: the names that a screen document may use, and the check that none of them goes away unseen.
#
# Applications store screens for years, so a component, a property, an enumeration value, a function or an argument that main has
# once stays, with its type. catalogs/names.tsv lists them all: catalog, place, type, required or -, values. A place is Text,
# Text.variant, juiAdd() or juiAdd(a). The shape inside an object or a list is not listed.
#
# names.sh write OUT [BASIC_SCHEMA]    writes the list from catalogs/*/catalog.json and, with the basic catalog of an a2ui
#                                      checkout, Basic with tools/catalog/basic_extensions.json and basic_functions.json;
#                                      without it Basic's lines are kept
# names.sh check BASE HEAD BREAKS      BASE and HEAD are two such lists. A break: a place is gone, has another type, lost a value,
#                                      became required, or is new and required on a component or function that BASE has. Each break
#                                      needs its line in BREAKS (catalogs/breaks.tsv): catalog, place, what (gone, type, value,
#                                      required) and why.
# Exit 0: fine; 1: a break that is not listed, or a line of BREAKS without a reason; 2: usage.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
write_jq="$here/write.jq"
check_jq="$here/check.jq"
work="$(mktemp -d "${TMPDIR:-/tmp}/names.XXXXXX")"
trap 'rm -rf "$work"' EXIT

usage() {
  sed -n '2,16p' "$0" >&2
}

write_names() {
  local out="$1" schema="${2:-}"
  {
    printf '# Every name a screen document may use, made by tools/catalog/names.sh write. A name stays: see catalogs/breaks.tsv.\n'
    if [ -n "$schema" ]; then
      jq -r --arg basic 1 --slurpfile ext "$here/basic_extensions.json" --slurpfile funcs "$here/basic_functions.json" \
        -f "$write_jq" "$schema"
    else
      awk -F '\t' '$1 == "basic" { print }' "$root/catalogs/names.tsv"
    fi
    for path in "$root"/catalogs/*/catalog.json; do
      [ -f "$path" ] || continue
      jq -r --arg basic 0 --argjson ext null --argjson funcs null -f "$write_jq" "$path"
    done
  } > "$work/names.tsv"
  mv "$work/names.tsv" "$out"
}

check_names() {
  local base="$1" head="$2" breaks="$3" result
  result="$(jq -nc --rawfile base "$base" --rawfile head "$head" --rawfile breaks "$breaks" \
    --arg base_path "$base" --arg head_path "$head" --arg breaks_path "$breaks" -f "$check_jq")"
  printf '%s' "$result" | jq -r '.error // empty' >&2
  printf '%s' "$result" | jq -r '.found[]' >&2
  if printf '%s' "$result" | jq -e '(.error != null) or ((.found | length) > 0) or (.count == 0)' > /dev/null; then
    exit 1
  fi
  printf 'names: %s names, none lost\n' "$(printf '%s' "$result" | jq -r '.count')"
}

case "${1:-}" in
  write)
    [ $# -ge 2 ] && [ $# -le 3 ] || { usage; exit 2; }
    write_names "$2" "${3:-}"
    ;;
  check)
    [ $# -eq 4 ] || { usage; exit 2; }
    check_names "$2" "$3" "$4"
    ;;
  *)
    usage
    exit 2
    ;;
esac
