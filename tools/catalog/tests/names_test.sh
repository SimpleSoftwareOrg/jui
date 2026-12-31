#!/usr/bin/env bash
# tools/catalog/tests/names_test.sh: tools/catalog/names.sh check is red for each kind of break and green for what stored screens can bear.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
names="$here/../names.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
row() { printf '%s\t%s\t%s\t%s\t%s\n' "$@"; }
{ row c Card component - ""; row c Card.title string required ""; row c Card.tone enum - "loud,quiet"; row c "add()" number - ""; row c "add(a)" any required ""; } > "$work/base"
: > "$work/none"
says() { # says STATUS WORDS HEAD BREAKS: check answers so
  local status=0
  "$names" check "$work/base" "$3" "$4" > "$work/out" 2>&1 || status=$?
  { [ "$status" = "$1" ] && grep -qF "$2" "$work/out"; } || { echo "names_test: wanted $1 and '$2', got $status: $(cat "$work/out")" >&2; failures=$((failures + 1)); }
}
says 0 "5 names, none lost" "$work/base" "$work/none"
grep -v "Card.title" "$work/base" > "$work/gone"
says 1 "c Card.title: gone" "$work/gone" "$work/none"
printf 'c\tCard.title\tgone\tno page has shown a title since 2.0\n' > "$work/listed"
says 0 "none lost" "$work/gone" "$work/listed"
printf 'c\tCard.title\tgone\t\n' > "$work/silent"
says 1 "a line is catalog, place, what and why" "$work/gone" "$work/silent"
sed 's/string/number/' "$work/base" > "$work/type"
says 1 "c Card.title: type" "$work/type" "$work/none"
says 1 "c Card.title: type" "$work/type" "$work/listed"
sed 's/loud,quiet/quiet/' "$work/base" > "$work/value"
says 1 "c Card.tone: value" "$work/value" "$work/none"
sed 's/enum	-/enum	required/' "$work/base" > "$work/required"
says 1 "c Card.tone: required" "$work/required" "$work/none"
{ cat "$work/base"; row c "add(b)" any required ""; } > "$work/more"
says 1 "c add(b): required" "$work/more" "$work/none"
{ sed 's/string	required/string	-/; s/loud,quiet/loud,plain,quiet/' "$work/base"; row c "add(b)" any - ""; row c Table component - ""; row c Table.rows any required ""; } > "$work/wider"
says 0 "8 names, none lost" "$work/wider" "$work/none"
says 1 "" "$work/none" "$work/none"
tools="$work/tree/tools/catalog"
mkdir -p "$tools" "$work/tree/catalogs/none"
cp "$here"/../{names.sh,write.jq,check.jq} "$tools/"
part='{"properties": {"component": {"const": "Button"}, "text": {"type": "string"}}}'
{ printf '{"components": {"Button": {"allOf": [{"type": "object"}, {"properties": {"weight": {"type": "number"}}}, %s]}, "Text": %s},' "$part" "$part"
  printf ' "functions": {"now": {"returnType": "string"}}, "$defs": {"anyFunction": {"oneOf": [{"$ref": "#/functions/now"}]}}}\n'; } > "$work/basic.json"
writes() { # writes STATUS WORDS EXTENSIONS FUNCTIONS: write with the Basic catalog above answers so, in its list or on its error stream
  local status=0
  printf '%s\n' "$3" > "$tools/basic_extensions.json"
  printf '%s\n' "$4" > "$tools/basic_functions.json"
  "$tools/names.sh" write "$work/list" "$work/basic.json" 2> "$work/out" || status=$?
  [ "$status" != 0 ] || cp "$work/list" "$work/out"
  { [ "$status" = "$1" ] && grep -qF -- "$2" "$work/out"; } || { echo "names_test: write: wanted $1 and '$2', got $status: $(cat "$work/out")" >&2; failures=$((failures + 1)); }
}
writes 0 "$(row basic Button.juiBusy boolean - "")" '{"Button": {"juiBusy": {"type": "boolean"}}}' '{}'
writes 0 "$(row basic Text.juiTone string - "")" '{"Text": {"juiTone": {"type": "string"}}}' '{}'
writes 0 "$(row basic "juiAdd()" number - "")" '{}' '{"juiAdd": {"returnType": "number"}}'
writes 5 "no component Gone" '{"Gone": {"juiTone": {"type": "string"}}}' '{}'
writes 5 "now is one of the Basic catalog now" '{}' '{"now": {"returnType": "number"}}'
sed 's/"component"/"kind"/g' "$work/basic.json" > "$work/kind.json" && mv "$work/kind.json" "$work/basic.json"
writes 5 "Button has no part with the property component" '{"Button": {"juiBusy": {"type": "boolean"}}}' '{}'
writes 5 "Text has no part with the property component" '{"Text": {"juiBusy": {"type": "boolean"}}}' '{}'
[ "$failures" = 0 ] && echo "names_test: all hold"
