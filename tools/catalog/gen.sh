#!/usr/bin/env bash
# tools/catalog/gen.sh SCHEMA OUT [SYMBOL [LAYOUT]]: the validation tables of an A2UI catalog's JSON Schema as C data.
# Reads the catalog definition SCHEMA (the basic catalog: catalogs/basic/v1/catalog.json of an a2ui checkout; a JUI package catalog:
# catalogs/<name>/catalog.json) with jq (gen.jq) and writes OUT (protocol/catalogs/basic.c,
# protocol/catalogs/<name>.c), const tables of protocol/catalogs/catalogs.h named after SYMBOL (default basic; a package: its name):
# the catalog id and protocol version, the catalog hash (the first 8 bytes, big-endian, of the SHA-256 of SCHEMA's bytes as read),
# each component's properties (name, value kind, enum values, required, slot: the `key` of its records, its position in the list),
# whether its schema is closed and checkable, its allowedParents and allowedChildren, its Child-typed locations (property-relative
# pointer patterns, `*` for an array index), the members of an object property or of an array property's object items (name,
# kind, required; the owning row closed when additionalProperties or unevaluatedProperties is false; one level: a member's own
# object schema with a constraint stops gen.sh), the minimum and maximum of number properties and members (a sparse bounds table, $ref
# and allOf resolved), and each function's arguments, return kind and callers. LAYOUT, for a JUI package
# catalog, is the output of `tools/packages/catalog.sh json SCHEMA` (docs/packages.md): a component property's slot is then the
# layout's slot, `weight` 7, any other property (the Child-typed ones) none, 255, and the catalog's flags carry
# catalog_package_layout (the protocol then sends a listed enumeration value as its index plus one, a number).
# A value that is only a DataBinding has the kind binding (a data model path; no literal, no call); as one branch of a union it counts as dynamic_value.
# For the basic catalog OUT also holds protocol_catalog_basic_extensions, JUI's Basic extension properties of basic_extensions.json
# (which `extend` of gen.jq adds to the schema) as JSON text, each component's property names, which protocol_capabilities advertises.
# The catalog lane may regenerate the protocol's package tables (protocol/catalogs/<name>.c, the known.c listing) with this
# command in the pull request that edits a schema: tools/catalog/gen.sh catalogs/<name>/catalog.json
# protocol/catalogs/<name>.c <name> <(tools/packages/catalog.sh json catalogs/<name>/catalog.json). This generator stays the protocol
# lane's.
# A v1.0 catalog must pass the load rules of A2UI v1.0 first (check_catalog of gen.jq): a catalogId; component, property,
# function, argument and extension key names that are UAX #31 identifiers (the four @ envelope properties
# aside); catalog and component metadata holding only extensions; requiresUserActivation only on rendererOnly functions; no
# $ref outside the document but to common_types.json. Entries an anyComponent or anyFunction union of $defs leaves out are not
# loaded.
# conformance/tools/emit.jq includes gen.jq to write the tables of the suites' own catalogs the same way.
# Exit 0: OUT written.
set -euo pipefail
export LC_ALL=C.UTF-8
[ $# -ge 2 ] && [ $# -le 4 ] || { echo "usage: gen.sh SCHEMA OUT [SYMBOL [LAYOUT]]" >&2; exit 2; }
here="$(cd "$(dirname "$0")" && pwd)"
schema="$1" out="$2" symbol="${3:-basic}"
[ -r "$schema" ] || { echo "gen.sh: cannot read $schema" >&2; exit 1; }
digest="$(sha256sum < "$schema" | cut -c1-16)"
made="$(jq -L "$here" --arg out "$out" --arg symbol "$symbol" --arg digest "$digest" --slurpfile layout "${4:-/dev/null}" \
  --slurpfile extensions "$here/basic_extensions.json" --slurpfile functions "$here/basic_functions.json" \
  --rawfile basic "$here/../../protocol/catalogs/basic.c" '
  include "gen";
  "protocol_catalog_\($symbol)" as $name | ($symbol == "basic") as $is_basic
  | try ((if $is_basic then extend($extensions[0]; $functions[0]) else . end) | catalog_tables(null; null; $digest; $layout[0])
      | . as $tables | emit($name; "static "; ""; "NULL"; if $is_basic then {} else $basic | enum_slices end)
      | {text: (["#include <stddef.h>", "", "#include \"protocol/catalogs/catalogs.h\"", ""] + .lines
           + (if $is_basic then extension_listing($name; $extensions[0]; $functions[0]) else [] end) + .catalog | join("\n")),
         summary: "\($out): \($tables.types | length) components, \($tables.functions | length) functions, hash \($digest), \(.bytes | add) bytes of tables (\(.bytes | to_entries | map("\(.key) \(.value)") | join(", ")))"})
    catch (if type == "object" then .catalog else . end | error)' "$schema")" || { echo "gen.sh: $schema gives no tables" >&2; exit 1; }
jq -r .text <<< "$made" > "$out"
jq -r .summary <<< "$made"
