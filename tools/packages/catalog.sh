#!/usr/bin/env bash
# tools/packages/catalog.sh MODE CATALOG [PREFIX]: what the binary records and a package need from a JUI catalog (catalogs/<name>/catalog.json,
# an A2UI v1.0 catalog document; docs/packages.md "Catalogs"). A component's type index is its place in `components`; a property's slot
# is its place among the component's properties (`properties`, or those of every `allOf` entry, in order), leaving out `component`,
# `child`, `children` and every property of type Child or ChildList (children records, in order, not slots) and `weight` (slot 7 of
# every component, the SDK's sdk_slot_weight): the first 7 take slots 0 to 6, the next 8 take slots 8 to 15. At most 15 per component.
#   layout   the catalog's binary layout as text: the catalog id, then one line per component, `Name<TAB>property,property,...`
#   hash     the catalog hash: the first 8 bytes of the SHA-256 of the catalog file, its bytes as read, as 0x and 16 hex digits
#            (docs/records.md). The protocol's `catalog` record carries it; the package descriptor carries its low 32 bits, and the
#            core binds a package only to a catalog whose hash has the same low word
#   json     {catalogId, hash, components: [{name, kind, properties: [{name, slot, values}], sizeHint}]}, for the protocol and the scenario
#            compiler; every component's properties end with `weight` at slot 7, so a weighted package component keeps its weight in a Row
#            or Column; sizeHint, only where the component's metadata.extensions.juiSizeHint gives one, is {width, height} in dp (each
#            0 to 65535, 0 or absent: none), the size of its loading placeholder (the protocol's `catalog` record carries it, docs/records.md)
#   header   the package's C header of kinds, slots, enumeration values (index + 1, as sdk_number reads them; none for a list of more
#            than 16, such as icon names) and the hash, every name under PREFIX (packages/<name>/src/catalog.h)
# The enumeration values of a property are those of its `enum`, also behind a `$ref` into `$defs` and in a branch of `anyOf`: a word that may
# also be bound to the data model.
# Exit 0: done; 1: the catalog breaks a rule above.
set -euo pipefail
export LC_ALL=C
mode="$1" catalog="$2" prefix="${3:-}"
model="$(jq -e -c '
  def props: [(.properties // {} | to_entries[]), (.allOf // [] | .[] | .properties // {} | to_entries[])]
    | map(select((.key | IN("component", "weight", "child", "children")) or (.value["$ref"] // "" | test("/(Child|ChildList)$")) | not));
  def listed($defs): if has("enum") then .enum else
    [$defs[(.["$ref"] // "" | select(startswith("#/$defs/")) | ltrimstr("#/$defs/"))], (.anyOf // [] | .[]) | values | listed($defs)] | map(select(length > 0)) | first // [] end;
  (.["$defs"] // {}) as $defs
  | {catalogId, components: [.components | to_entries | to_entries[] | {name: .value.key, kind: .key,
    properties: [.value.value | props | to_entries[] | {name: .value.key, slot: (if .key < 7 then .key else .key + 1 end), values: (.value.value | listed($defs))}]}
    + (.value.value.metadata.extensions.juiSizeHint // null | if . then {sizeHint: .} else {} end)]}' "$catalog")" \
  || { echo "catalog: $catalog is not a catalog with catalogId and components" >&2; exit 1; }
jq -e '.catalogId | type == "string" and length > 0' <<< "$model" > /dev/null || { echo "catalog: $catalog has no catalogId" >&2; exit 1; }
wide="$(jq -r '.components[] | select((.properties | length) > 15) | .name' <<< "$model")"
[ -z "$wide" ] || { echo "catalog: $catalog: more than 15 properties in $wide" >&2; exit 1; }
layout() { jq -r '.catalogId, (.components[] | "\(.name)\t\(.properties | map(.name) | join(","))")' <<< "$model"; }
hash="0x$(sha256sum < "$catalog" | cut -c1-16)"
case "$mode" in
  layout) layout ;;
  hash) echo "$hash" ;;
  json) jq --arg hash "$hash" '{catalogId, hash: $hash, components: [.components[] | .properties += [{name: "weight", slot: 7, values: []}]]}' <<< "$model" ;;
  header)
    [[ "$prefix" =~ ^[a-z][a-z0-9_]*$ ]] || { echo "catalog: header needs a lower-case PREFIX" >&2; exit 1; }
    guard="$(tr '[:lower:]' '[:upper:]' <<< "JUI_PACKAGES_${prefix}_SRC_CATALOG_H")"
    jq -r --arg prefix "$prefix" --arg guard "$guard" --arg low "0x${hash:10:8}u" '
      def snake: gsub("(?<a>[a-z0-9])(?<b>[A-Z])"; "\(.a)_\(.b)") | ascii_downcase;
      def block(lines): if (lines | length) == 0 then empty else "enum {", (lines | .[]), "};", "" end;
      .components as $components
      | "#ifndef \($guard)", "#define \($guard)", "",
        "#define \($prefix)_catalog_hash \($low)", "",
        block([$components[] | "    \($prefix)_\(.name | snake) = \(.kind),"] + ["    \($prefix)_kind_count = \($components | length)"]),
        block([$components[] | (.name | snake) as $type | .properties[] | "    \($prefix)_\($type)_\(.name | snake) = \(.slot),"]),
        block([$components[] | (.name | snake) as $type | .properties[] | (.name | snake) as $property
          | .values | select(length <= 16) | to_entries[] | "    \($prefix)_\($type)_\($property)_\(.value | snake) = \(.key + 1),"]),
        "#endif"' <<< "$model"
    ;;
  *) echo "catalog: unknown mode $mode (layout, hash, json, header)" >&2; exit 2 ;;
esac
