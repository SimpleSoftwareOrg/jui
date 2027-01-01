#!/usr/bin/env bash
# conformance/tools/gen_cases.sh A2UI_DIR OUT: the A2UI conformance suites of an a2ui checkout as C tables.
# Reads conformance/core/<suite>.yaml and the basic catalog of the checkout at A2UI_DIR and writes OUT (conformance/generated/cases.c, git-ignored): one
# ConformanceCase per case (conformance/tests/runner/runner.h) and the ProtocolCatalog tables each case opens the protocol with. YAML is read here only
# (yaml.awk), never at run time; nothing of the checkout is committed. Then JUI's own suites, conformance/jui/<name>.yaml, as suite jui_<name>: the same
# case format, but the basic catalog (its catalogId, v1.0, or catalogPaths catalogs/basic/v1/catalog.json) is the protocol's own table,
# &protocol_catalog_basic, with JUI's Basic extensions (tools/catalog/basic_extensions.json), and catalogPaths catalogs/<name>/catalog.json of this
# repository is the protocol's generated table of that JUI package, &protocol_catalog_<name>, with its package layout. A get_renderer_capabilities case
# expects each root member it lists, null for a member that must be absent. Last, conformance/stored/<name>.json as suite jui_stored: screens as an
# application keeps them, each a list of components; strict mode takes each of them, for a screen that is stored may be years old.
# shape.jq looks at the kinds of their fields, cases.jq, nodes.jq and calls.jq read them, emit.jq writes them. $set there: basic, basic_id, files (the catalogs by path, {document, hash}), fixtures,
# packages (the catalogIds by path), extensions, functions, own (JUI's own suites).
set -euo pipefail
export LC_ALL=C.UTF-8
[ $# = 2 ] || { echo "usage: gen_cases.sh A2UI_DIR OUT" >&2; exit 2; }
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
a2ui="$(cd "$1" && pwd)" out="$2"
suites=(validator_v1_0 message_processor_v1_0 data_model data_model_pointers data_deletion error_responses reserved_keys composition_constraints
  add_catalog multi_catalog index_function validation_result expressions functions data_context actions accessibility adapter_conformance
  agent_function_routing agent_to_renderer catalog common_types message_processor_scaling node_resolution rpc_functions url_security_policy)
work="$(mktemp -d)"
trap 'rm -r "$work"' EXIT
yaml() { awk -f "$here/yaml.awk" "$1"; }

suite() { # suite NAME OWN: the cases on stdin as lines {suite, own, case}, a name that comes again with its number
  jq -c --arg suite "$1" --argjson own "$2" 'if type != "array" then [] else . end
    | reduce .[] as $case ({seen: {}, cases: []}; ($case.name | tostring) as $name | .seen[$name] += 1
        | .cases += [$case + if .seen[$name] > 1 and ($own | not) then {name: "\($name)#\(.seen[$name])"} else {} end])
    | .cases[] | {suite: $suite, own: $own, case: .}'
}
for name in "${suites[@]}"; do yaml "$a2ui/conformance/core/$name.yaml" | suite "$name" false; done > "$work/cases"
for file in "$root"/conformance/jui/*.yaml; do yaml "$file" | suite "jui_$(basename "$file" .yaml)" true; done >> "$work/cases"
for file in "$root"/catalogs/*/catalog.json; do jq -c --arg path "${file#"$root/"}" '{($path): .catalogId}' "$file"; done | jq -s add > "$work/packages"
jq -r .catalogId "$a2ui/catalogs/basic/v1/catalog.json" > "$work/basic_id"
for file in "$root"/conformance/stored/*.json; do
  jq -c --arg name "$(basename "$file" .json)" --rawfile basic "$work/basic_id" --slurpfile packages "$work/packages" '
    [{name: $name, action: "process_messages", protocolVersion: "1.0", strictMode: true, catalogPaths: (["catalogs/basic/v1/catalog.json"] + ($packages[0] | keys)),
      messages: [{version: "1.0", createSurface: {surfaceId: "stored", catalogId: ($basic | rtrimstr("\n")), components: .}}],
      expect: {surfaces: {stored: {components: (map({(.id): {component}}) | add)}}}}]' "$file" | suite jui_stored true
done >> "$work/cases"

jq -r 'select(.case.action == "resolve_nodes") | .case.fixture // empty' "$work/cases" | sort -u | while read -r path; do
  yaml "$a2ui/conformance/$path" | jq -c --arg path "$path" '{($path): (. // {})}'
done | jq -s 'add // {}' > "$work/fixtures"
{ jq -r '.case | (.catalogPaths, .steps[]?.addCatalogPaths | arrays[]), (.catalogPath | strings)' "$work/cases"
  jq -L "$root/tools/catalog" -L "$here" -r 'include "cases"; .[].catalog | alt("../catalogs/basic/v1/catalog.json") | fixture_path' "$work/fixtures"; } | sort -u | while read -r path; do
  [ -f "$a2ui/$path" ] || continue
  jq -c --arg path "$path" --arg hash "$(sha256sum < "$a2ui/$path" | cut -c1-16)" '{($path): {document: ., hash: $hash}}' "$a2ui/$path"
done | jq -s 'add // {}' > "$work/files"

mkdir -p "$(dirname "$out")"
jq -rn -L "$root/tools/catalog" -L "$here" --slurpfile basic "$a2ui/catalogs/basic/v1/catalog.json" --slurpfile files "$work/files" --slurpfile fixtures "$work/fixtures" \
  --slurpfile packages "$work/packages" --slurpfile extensions "$root/tools/catalog/basic_extensions.json" --slurpfile functions "$root/tools/catalog/basic_functions.json" '
  include "emit";
  {basic: $basic[0], basic_id: $basic[0].catalogId, files: $files[0], fixtures: $fixtures[0], packages: $packages[0], extensions: $extensions[0], functions: $functions[0], own: false} as $set
  | [inputs | .own as $own | build_case($set + {own: $own})] | c_file' "$work/cases" > "$out"
echo "generated $(wc -l < "$work/cases") cases from ${#suites[@]} suites and $(find "$root/conformance/jui" -name '*.yaml' | wc -l) JUI suites"
