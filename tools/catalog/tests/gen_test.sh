#!/usr/bin/env bash
# tools/catalog/tests/gen_test.sh [A2UI_DIR]: each package catalog catalogs/<name>/catalog.json has its checked-in table
# protocol/catalogs/<name>.c, as tools/catalog/gen.py makes it with the package layout of tools/packages/catalog.sh, with that file's
# hash, its property slots those of packages/<name>/src/catalog.h (slots.py), listed in protocol/catalogs/known.c, and no table is
# left without its catalog; a small catalog gives the expected tables, Child-typed locations and hash; leaf $defs give
# their bounds and member rows, and a constraint below a property's members stops gen.py. With A2UI_DIR, an
# a2ui checkout (at the commit of conformance/a2ui.version), also the checked-in protocol/catalogs/basic.c is what gen.py makes of its
# basic catalog, with that file's hash. catalogs/names.tsv is what names.py makes of the catalogs, and names_test.sh holds. Also runs tools/agent_index/tests/agent_index_test.py. PYTHON overrides python3. Exit 0: all hold; 1: one failed (printed); 2: usage.
set -euo pipefail
export LC_ALL=C
[ $# -le 1 ] || { echo "usage: gen_test.sh [A2UI_DIR]" >&2; exit 2; }
here="$(cd "$(dirname "$0")" && pwd)"
root="$(git -C "$here" rev-parse --show-toplevel)"
python="${PYTHON:-python3}"
gen="$root/tools/catalog/gen.py"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "gen_test: $1" >&2; failures=$((failures + 1)); }
digest() { sha256sum "$1" | cut -c1-16; }

extensions_ok() { # extensions_ok BASIC_C EXTENSIONS_JSON FUNCTIONS_JSON
  local listed wanted
  listed="$(awk '
    /protocol_catalog_basic_extensions\[\][[:space:]]*=/ { inside = 1 }
    inside {
      line = $0
      while (match(line, /"([^"\\]|\\.)*"/)) {
        print substr(line, RSTART, RLENGTH)
        line = substr(line, RSTART + RLENGTH)
      }
      if (index($0, ";")) exit
    }
  ' "$1" | jq -S -s 'add | fromjson | with_entries(.value |= sort)')"
  wanted="$(jq -S --slurpfile funcs "$3" '(. + {functions: $funcs[0]}) | with_entries(.value |= (keys | sort))' "$2")"
  [ -n "$listed" ] && [ "$listed" = "$wanted" ]
}

current() { # current SCHEMA NAME [LAYOUT]: protocol/catalogs/NAME.c is what gen.py makes of SCHEMA (with LAYOUT), with SCHEMA's hash
  local table="$root/protocol/catalogs/$2.c" hash
  "$python" -I "$gen" "$1" "$work/$2.c" "$2" ${3:+"$3"} > "$work/$2.txt" || { fail "the $2 catalog does not generate"; return; }
  local schema="${1#"$root/"}" layout=""
  [ -z "${3:-}" ] || layout=" <(tools/packages/catalog.sh json $schema)"
  cmp -s "$work/$2.c" "$table" ||
    fail "protocol/catalogs/$2.c is stale or missing: run python3 -I tools/catalog/gen.py $schema protocol/catalogs/$2.c $2$layout (the catalog lane may, in the pull request that edits the schema)"
  hash="$(digest "$1")"
  tr -d ' 
' < "$table" 2> /dev/null | grep -qE "(protocol_catalog_$2_locations|NULL),0x${hash}u," || fail "protocol/catalogs/$2.c does not carry the hash of its catalog, $hash"
  echo "$2: $(sed 's/^[^:]*: //' "$work/$2.txt")" >> "$work/summary"
}

: > "$work/summary"
for schema in "$root"/catalogs/*/catalog.json; do
  name="$(basename "$(dirname "$schema")")"
  "$root/tools/packages/catalog.sh" json "$schema" > "$work/$name.layout" || { fail "tools/packages/catalog.sh refuses catalogs/$name"; continue; }
  current "$schema" "$name" "$work/$name.layout"
  header="$root/packages/$name/src/catalog.h"
  if [ -f "$header" ]; then
    "$python" -I "$here/slots.py" "$gen" "$schema" "$work/$name.layout" "$header" "$name" || fail "the $name slots are not those of packages/$name/src/catalog.h"
  fi
  grep -qF "&protocol_catalog_$name" "$root/protocol/catalogs/known.c" || fail "protocol/catalogs/known.c does not list protocol_catalog_$name: add &protocol_catalog_$name to protocol_catalog_known"
done
for table in "$root"/protocol/catalogs/*.c; do
  name="$(basename "$table" .c)"
  case "$name" in basic | defaults | known) continue ;; esac
  [ -f "$root/catalogs/$name/catalog.json" ] || fail "protocol/catalogs/$name.c has no catalogs/$name/catalog.json"
done
if [ $# = 1 ]; then
  current "$1/catalogs/basic/v1/catalog.json" basic
  grep -q '"tabs/\*/child" "\\000"' "$root/protocol/catalogs/basic.c" || fail "Tabs has no Child-typed location tabs/*/child"
  extensions_ok "$root/protocol/catalogs/basic.c" "$root/tools/catalog/basic_extensions.json" "$root/tools/catalog/basic_functions.json" ||
    fail "protocol/catalogs/basic.c does not list the Basic extensions of tools/catalog/basic_extensions.json and basic_functions.json"
fi
PYTHON="$python" "$here/names_test.sh" || fail "tools/catalog/names.py check does not find a break"
"$python" -I "$root/tools/catalog/names.py" write "$work/names.tsv" ${1:+"$1/catalogs/basic/v1/catalog.json"} && cmp -s "$work/names.tsv" "$root/catalogs/names.tsv" ||
  fail "catalogs/names.tsv is stale: run python3 -I tools/catalog/names.py write catalogs/names.tsv [A2UI_DIR/catalogs/basic/v1/catalog.json]"

cat > "$work/small.json" <<'JSON'
{
  "catalogId": "small",
  "protocolVersion": "1.0",
  "components": {
    "Note": {
      "type": "object",
      "allOf": [{"properties": {"component": {"const": "Note"}, "text": {"type": "string"}, "size": {"enum": ["s", "m"]}}}],
      "required": ["component", "text"],
      "unevaluatedProperties": false
    },
    "Deck": {
      "type": "object",
      "properties": {
        "component": {"const": "Deck"},
        "cards": {"type": "array", "items": {"type": "object", "properties": {"label": {"type": "string"},
          "child": {"$ref": "common_types.json#/$defs/Child"}}}},
        "cover": {"$ref": "common_types.json#/$defs/ComponentId"}
      },
      "required": ["component", "cards"]
    }
  },
  "functions": {
    "shout": {
      "type": "object",
      "returnType": "string",
      "allowedCallers": "rendererOrAgent",
      "properties": {
        "@call": {"const": "shout"},
        "args": {"type": "object", "properties": {"value": {"type": "string"}}, "required": ["value"], "unevaluatedProperties": false}
      }
    }
  }
}
JSON
"$python" -I "$gen" "$work/small.json" "$work/small.c" small > "$work/small.txt" || fail "a small catalog does not generate"
grep -q ": 2 components, 1 functions, hash $(digest "$work/small.json"), " "$work/small.txt" ||
  fail "the small catalog does not count two components and one function, or its hash is not that of its bytes"
grep -q '"Note" "\\000"' "$work/small.c" || fail "the small catalog does not name Note"
grep -q 'const ProtocolCatalog protocol_catalog_small = ' "$work/small.c" || fail "the small catalog is not named by SYMBOL"
grep -q 'protocol_catalog_small_types\[\] = {{[0-9]*, 3, 0, 2, ' "$work/small.c" || fail "Note is not declared and closed with two properties"
grep -q '{[0-9]*, catalog_kind_enum, 0, 0, 2, 1}' "$work/small.c" || fail "size is not an enum of two values"
grep -q 'protocol_catalog_small_functions\[\] = {{[0-9]*, catalog_kind_string, 7, ' "$work/small.c" || fail "shout is not a closed string function for both callers"
grep -q '"cards/\*/child" "\\000"' "$work/small.c" || fail "Deck has no Child-typed location cards/*/child"
grep -q 'protocol_catalog_small_locations\[\] = {{[0-9]*, catalog_kind_component_id, 0}, {[0-9]*, catalog_kind_component_id, 1}};' "$work/small.c" ||
  fail "Deck's locations are not cards/*/child on property 0 and cover on property 1"
grep -q 'protocol_catalog_small_types\[\] = {{[0-9]*, 3, 0, 2, 0, 0, 0, 0, 0, 0}, {[0-9]*, 1, 2, 2, 0, 0, 0, 0, 0, 2}};' "$work/small.c" ||
  fail "Note has no location and Deck has two"
cat > "$work/bound.json" <<'JSON'
{"catalogId": "bound", "components": {"Pick": {"type": "object", "properties": {"component": {"const": "Pick"},
  "selection": {"$ref": "common_types.json#/$defs/DataBinding"},
  "either": {"oneOf": [{"type": "array"}, {"$ref": "common_types.json#/$defs/DataBinding"}]}}}}}
JSON
"$python" -I "$gen" "$work/bound.json" "$work/bound.c" bound > /dev/null || fail "a catalog with a DataBinding property does not generate"
grep -q 'protocol_catalog_bound_properties\[\] = {{[0-9]*, catalog_kind_binding, 0, 0, 0, 0}, {[0-9]*, catalog_kind_any, 0, 0, 0, 1}};' "$work/bound.c" ||
  fail "a DataBinding property is not of kind binding, or a DataBinding branch of a union is not widened"
if grep -q '_extensions\[\]' "$work/bound.c"; then fail "a catalog other than basic lists the Basic extensions"; fi
jq '.components |= (to_entries | .[0].value.metadata.extensions.juiSizeHint = {"height": 48} | from_entries)' \
  "$root/catalogs/nav/catalog.json" > "$work/hinted.json"
"$python" -I "$gen" "$work/hinted.json" "$work/hinted.c" hinted <("$root/tools/packages/catalog.sh" json "$work/hinted.json") > /dev/null ||
  fail "a catalog with a juiSizeHint does not generate"
grep -q 'protocol_catalog_hinted_size_hints\[\] = {0, 48, 0, 0' "$work/hinted.c" || fail "the first component's juiSizeHint is not 0 wide and 48 high"
if grep -q 'size_hints' "$work/small.c"; then fail "a catalog without a juiSizeHint has size hints"; fi
if grep -q '_defaults' "$work/small.c"; then fail "a catalog without argument defaults has a defaults table"; fi
if grep -q '_type_metadata' "$work/small.c"; then fail "a catalog without component metadata has a metadata table"; fi
jq '.components.Deck.metadata = {"extensions": {"com_example_trace": 1}}' "$work/small.json" > "$work/meta.json"
"$python" -I "$gen" "$work/meta.json" "$work/meta.c" meta > /dev/null || fail "a catalog with component metadata does not generate"
grep -q 'protocol_catalog_meta_type_metadata\[\] = {0, [1-9][0-9]*};' "$work/meta.c" &&
  grep -qF '"{\"extensions\":{\"com_example_trace\":1}}" "\000"' "$work/meta.c" || fail "Deck does not carry its metadata"
cat > "$work/quote.json" <<'JSON'
{"catalogId": "quote", "components": {}, "functions": {"quote": {"type": "object", "properties": {"@call": {"const": "quote"},
  "args": {"type": "object", "properties": {"symbol": {"type": "string"}, "currency": {"type": "string", "default": "USD"},
  "options": {"type": "object", "properties": {"extendedHours": {"type": "boolean", "default": false}}}}}}}}}
JSON
"$python" -I "$gen" "$work/quote.json" "$work/quote.c" quote > /dev/null || fail "a catalog with argument defaults does not generate"
grep -q 'protocol_catalog_quote_properties\[\] = {{[0-9]*, catalog_kind_string, 0, 0, 0, [0-9]*}, {[0-9]*, catalog_kind_string, 0, 0, 0, [0-9]*},' "$work/quote.c" &&
  grep -q '{[0-9]*, catalog_kind_object, 0, 3, 1, [0-9]*}, {[0-9]*, catalog_kind_any, 0, 0, 0, 255}};' "$work/quote.c" ||
  fail "options does not link its one member row after the arguments"
grep -q 'protocol_catalog_quote_defaults\[\] = {0, [1-9][0-9]*, 0, [1-9][0-9]*};' "$work/quote.c" && grep -q '"\\"USD\\"" "\\000"' "$work/quote.c" &&
  grep -q '"false" "\\000"' "$work/quote.c" || fail "currency and options.extendedHours do not carry their defaults"
jq '.functions.quote.properties.args.properties.options.properties.extendedHours = {"type": "object", "properties": {"deep": {"default": 1}}}' \
  "$work/quote.json" > "$work/deep.json"
if "$python" -I "$gen" "$work/deep.json" "$work/deep.c" deep > /dev/null 2>&1; then fail "a default below an argument's members is accepted"; fi
if grep -q '_bounds' "$work/small.c" || ! tr -d ' \n' < "$work/small.c" | grep -qF 'NULL,NULL,NULL,NULL,0};'; then
  fail "a catalog without minimum or maximum has a bounds table"
fi
cat > "$work/leaf.json" <<'JSON'
{"catalogId": "leaf", "components": {"Select": {"type": "object", "properties": {"component": {"const": "Select"},
  "weight": {"$ref": "#/$defs/Weight"}, "options": {"type": "array", "items": {"$ref": "#/$defs/Option"}},
  "composite": {"$ref": "#/$defs/Composite"}}}},
  "$defs": {"Weight": {"type": "number", "minimum": 1, "exclusiveMaximum": 10},
    "Option": {"type": "object", "properties": {"label": {"type": "string"}, "value": {"type": "string"}}, "required": ["label", "value"]},
    "Composite": {"type": "object", "allOf": [{"$ref": "#/$defs/Option"}, {"properties": {"disabled": {"type": "boolean"}}}],
      "unevaluatedProperties": false}}}
JSON
"$python" -I "$gen" "$work/leaf.json" "$work/leaf.c" leaf > /dev/null || fail "a catalog with leaf \$defs does not generate"
grep -q 'protocol_catalog_leaf_bounds\[\] = {{0, 11, 1.0, 10.0}};' "$work/leaf.c" &&
  tr -d ' \n' < "$work/leaf.c" | grep -qF 'protocol_catalog_leaf_bounds,1};' ||
  fail "weight does not carry its minimum 1 and exclusive maximum 10 in the bounds table"
grep -q '{[0-9]*, catalog_kind_array, 4, 3, 2, 1}' "$work/leaf.c" && grep -q '{[0-9]*, catalog_kind_object, 6, 5, 3, 2}' "$work/leaf.c" ||
  fail "options does not link its items' two member rows, or the closed composite its three"
grep -q '{[0-9]*, catalog_kind_string, 1, 0, 0, 255}, {[0-9]*, catalog_kind_boolean, 0, 0, 0, 255}};' "$work/leaf.c" ||
  fail "the composite's member rows do not keep the required value and the optional disabled"
jq '."$defs".Composite.allOf[1].properties.nested = {"type": "object", "properties": {"x": {"type": "string"}}, "required": ["x"]}' \
  "$work/leaf.json" > "$work/nested.json"
if "$python" -I "$gen" "$work/nested.json" "$work/nested.c" nested > /dev/null 2>&1; then fail "a required member below a property's members is accepted"; fi
sed 's/"cards"/"a\/b"/' "$work/small.json" > "$work/slash.json"
if "$python" -I "$gen" "$work/slash.json" "$work/slash.c" 2> /dev/null; then fail "a Child-typed location under a key with / generated"; fi
if "$python" -I "$gen" "$work/missing.json" "$work/missing.c" 2> /dev/null; then fail "a missing schema generated"; fi

"$python" -I "$root/tools/agent_index/tests/agent_index_test.py" || fail "tools/agent_index"
[ "$failures" = 0 ] || exit 1
echo "gen_test: the catalog tables are current"
cat "$work/summary"
