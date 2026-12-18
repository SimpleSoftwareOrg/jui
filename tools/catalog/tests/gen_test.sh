#!/usr/bin/env bash
# tools/catalog/tests/gen_test.sh A2UI_DIR: the checked-in protocol/catalogs/basic.c is what tools/catalog/gen.py makes of the
# basic catalog of the a2ui checkout A2UI_DIR (at the commit of conformance/a2ui.version), and a small catalog gives the expected
# tables. PYTHON overrides python3. Exit 0: all hold; 1: one failed (printed); 2: usage.
set -euo pipefail
export LC_ALL=C
[ $# = 1 ] || { echo "usage: gen_test.sh A2UI_DIR" >&2; exit 2; }
here="$(cd "$(dirname "$0")" && pwd)"
root="$(git -C "$here" rev-parse --show-toplevel)"
python="${PYTHON:-python3}"
gen="$root/tools/catalog/gen.py"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "gen_test: $1" >&2; failures=$((failures + 1)); }

"$python" -I "$gen" "$1/catalogs/basic/v1/catalog.json" "$work/basic.c" > "$work/basic.txt" || fail "the basic catalog does not generate"
cmp -s "$work/basic.c" "$root/protocol/catalogs/basic.c" || fail "protocol/catalogs/basic.c is stale: run tools/catalog/gen.py"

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
grep -q ': 1 components, 1 functions, ' "$work/small.txt" || fail "the small catalog does not count one component and one function"
grep -q '"Note" "\\000"' "$work/small.c" || fail "the small catalog does not name Note"
grep -q 'const ProtocolCatalog protocol_catalog_small = ' "$work/small.c" || fail "the small catalog is not named by SYMBOL"
grep -q 'protocol_catalog_small_types\[\] = {{[0-9]*, 3, 0, 2, ' "$work/small.c" || fail "Note is not declared and closed with two properties"
grep -q '{[0-9]*, catalog_kind_enum, 0, 0, 2}' "$work/small.c" || fail "size is not an enum of two values"
grep -q 'protocol_catalog_small_functions\[\] = {{[0-9]*, catalog_kind_string, 7, ' "$work/small.c" || fail "shout is not a closed string function for both callers"
if "$python" -I "$gen" "$work/missing.json" "$work/missing.c" 2> /dev/null; then fail "a missing schema generated"; fi

[ "$failures" = 0 ] || exit 1
echo "gen_test: protocol/catalogs/basic.c is current; $(sed 's/^[^:]*: //' "$work/basic.txt")"
