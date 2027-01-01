# conformance/tools/cases.jq: a case of a conformance suite as the record that emit.jq writes as C: for gen_cases.sh, which says what $set holds.
# This file has what the cases share, and the messages, the data model and the catalogs; nodes.jq the trees and views, calls.jq the functions.
include "gen";

def alt(other): if truthy then . else other end; # a value, or the other one when it is nothing: null, false, 0, "", [] or {}
def dict: if type == "object" then . else {} end;
def rows: if type == "array" then .[] else empty end;
def given($key; other): if has($key) then .[$key] else other end;
def version_text: if . == null then null else normalize_version end;
def no_error: {category: null, code: null, surface_id: null, path: null, function_call_id: null};
def skip($reason): .status = "skip" | .reason = $reason;
def notimpl($reason): .status = "notimpl" | .reason = $reason;
def step_of($messages; $allowed): {messages: ($messages | map(tojson)), error: null, surfaces: [], allowed: $allowed, catalogs: null, values: []};

def basic_path: "catalogs/basic/v1/catalog.json";
def probe_name: "probe";
def accessibility_attributes: ["label", "description", "live", "hidden"];
def core_attributes: ["role", "checked"];
def core_roles: ["none", "text", "button", "group", "img", "checkbox", "textbox", "list", "listitem", "separator", "status", "alert", "dialog", "tablist", "tab", "tabpanel", "menu",
  "menuitem", "navigation", "heading", "link", "radio", "switch", "slider", "progressbar", "tooltip"];

# --- versions

def case_version: if .protocolVersion == null and (.catalog | type) == "object" then .catalog.protocolVersion else .protocolVersion end | version_text;
def path_version: . as $path | first((["v0_8", "0.8"], ["v08", "0.8"], ["v0_9_1", "0.9.1"], ["v0_9", "0.9"], ["v09", "0.9"], ["", null]) | select(.[0] as $part | $path | contains($part))[1]);

# --- messages

def unbatched:
  if type == "object" and (.messages | type) == "array" then .messages | unbatched
  elif type == "array" then map(unbatched) | add // []
  else [.] end;
def step_messages: .messages | alt(null) // null;
def raw_messages: (.messages | alt(null)) as $messages | if $messages != null then $messages else .payload | alt(null) end;
def raw_of_step: raw_messages as $raw | if $raw != null then $raw elif has("message") then [.message] else [] end;
def all_messages: ((raw_messages // []) | unbatched) + ([(.steps | rows) | raw_of_step | unbatched] | add // []);
def components_of: objects | (.createSurface | alt(null)) as $create | (if $create != null then $create else .updateComponents end) | dict | .components | rows;
def surface_message($surface; $catalog; $extra): {version: "1.0", createSurface: ({surfaceId: $surface, catalogId: $catalog} + $extra)};

# --- catalogs: {id, version, document, hash, inline, definition}, or {id, version, builtin} for a table that the protocol has

def basic($set; $id; $version):
  if $set.own and $id == $set.basic_id and $version == "1.0" then {id: $id, version: $version, builtin: "protocol_catalog_basic"} else {id: $id, version: $version, document: $set.basic} end;

def from_path($set; $version): # a path: a list, for a catalog has the name "test-catalog" too
  . as $path
  | if $set.own and $path == basic_path then [basic($set; $set.basic_id; "1.0")]
    elif $set.own and $set.packages[$path] != null then $set.packages[$path] as $id | [{id: $id, version: "1.0", builtin: "protocol_catalog_\($path / "/" | .[1])"}]
    else
      $set.files[$path] // error("no file \($path)") | . as {$document, $hash}
      | ($document.protocolVersion | version_text | alt($path | path_version) | alt($version)) as $own
      | ($document | .catalogId | alt($document.id) | alt("test-catalog")) as $id
      | [$id, (if $id != "test-catalog" then "test-catalog" else empty end) | {id: ., version: $own, document: $document, hash: $hash}]
    end;

def fixture_path: # a path in a fixture, from the folder conformance: one from the checkout's root
  reduce ("conformance/" + . | split("/")[]) as $part ([]; if $part == ".." and . != [] then .[:-1] elif $part | IN("", ".") then . else . + [$part] end) | join("/");
def inline_catalog($id; $version): {id: $id, version: (.protocolVersion | version_text | alt($version)), document: .};
def probe_catalog($kind): {id: probe_name, version: "1.0", document: {catalogId: probe_name, protocolVersion: "1.0",
  components: {Probe: {type: "object", properties: {value: {"$ref": "common_types.json#/$defs/\($kind)"}}}}}};

def for_case($set): # the catalogs that the case names, then those that its messages mention
  . as $case | (case_version | alt("1.0")) as $version | all_messages as $messages
  | [(.steps | rows) | (.addCatalogPaths | rows) | from_path($set; $version)[0].id] as $later
  | (.catalog | if type == "object" and (.catalogSchema | type) == "object" then .catalogSchema + {protocolVersion} else . end) as $single
  | [(if ($single | type) == "object" and ($single | has("components") or has("catalogId"))
      then $single | inline_catalog(.catalogId | alt("catalog-\($case.name)"); $version) + {inline: true} else empty end),
     ((.catalogs | rows) | objects | . as $item | given("catalogSchema"; .) | . as $schema | (.catalogId | alt($item.catalogId)) as $id | select($id | truthy)
      | inline_catalog($id; $item.protocolVersion | version_text | alt($version)) + {inline: true}),
     ((.catalogPaths | rows) | from_path($set; $version)[])] as $named
  | [basic($set; $set.basic_id, "basic", "standard", "v1.0:basic"; "1.0") | if .id == "standard" then .version = "0.9" else . end] as $known
  | (if (.expectError | type) == "object" and (.expectError.category | IN("CatalogError", "A2uiCatalogError")) then [] else
      [$messages[] | objects | . as $message | .createSurface | objects | .catalogId | strings
       | select(IN($later[], $named[].id, $known[].id) | not) | basic($set; .; $message.version | version_text | alt($version))] end) as $created
  | (reduce ($known + $named + $created)[] as $catalog ({}; if ($created | index([$catalog])) != null and has($catalog.id) then . else .[$catalog.id] = $catalog end)) as $registry
  | [$named[].id] as $explicit | ($messages | map(tojson)) as $texts
  | [$registry[] | select(.id | IN($explicit[]))] + [$registry[] | select(.id | IN($explicit[]) | not) | select((.id | tojson) as $id | any($texts[]; contains($id)))];

# --- what a case expects

def expected_error:
  if truthy | not then null elif type != "object" then no_error
  else . as $error | (.rendererError | dict | .error | dict) as $wire
  | {category, code: ($wire.code | alt($error.code)), surface_id: ($wire | given("surfaceId"; $error.surfaceId)), path: ($wire | given("path"; $error.path)),
     function_call_id: ($wire | given("functionCallId"; $error.functionCallId))} end;
def value_error: if truthy | not then null else expected_error + {message: .message} end;
def error_of: (.expectError | alt(null)) as $one | if $one != null then $one else .expect_error end;

def check_keys: ["isValid", "validationErrors", "validationResults", "validationResult"];
def expected_surfaces: # {surfaces} or {reason}
  if truthy | not then {surfaces: []} else
    ([keys_unsorted[] | select(. != "surfaces")][0]) as $unknown
    | [(.surfaces | alt({}))[] | keys_unsorted[] | select(IN("exists", "components", "dataModel", "sendDataModel", "metadata", check_keys[]) | not)][0] as $extra
    | if $unknown != null then {reason: "expect key \($unknown)"} elif $extra != null then {reason: "surface expect key \($extra)"} else
        {surfaces: [(.surfaces | alt({})) | to_entries[] | .key as $id | .value | {id: $id, exists, send_data_model: .sendDataModel,
           components: (.components | if type == "object" then [to_entries[] | .value + {id: .key}] else . end), data_model: .dataModel, metadata,
           subset: ((.components | type) == "object"), checks: (with_entries(select(.key | IN(check_keys[]))) as $found | reduce check_keys[] as $key ({}; if $found | has($key) then .[$key] = $found[$key] else . end) | alt(null))}]}
      end
  end;

# --- process_messages, validate

def message_steps:
  . as $case
  | if .action == "process_messages" and (has("messages") or has("payload")) then [{messages: (.messages | alt([$case.payload])), expectError, expect}]
    elif has("steps") | not then [.]
    else (.steps | length - 1) as $last
    | [.steps | to_entries[] | .key as $index | .value
       | if $index == $last and (error_of | truthy | not) then .expectError = ($case | error_of) else . end
       | if $index == $last and (.expect | truthy | not) then .expect = $case.expect else . end] end;

def allowed_of: .validationConfig | if type != "object" then -1
  else (.allowOrphanComponents | truthy | flag(1)) + (.allowDanglingReferences | truthy | flag(2)) + (.allowMissingRoot | truthy | flag(4)) end;

def scope_errors($raw): # the values that @index has outside of a template
  (if type == "object" then .message | alt("") else "" end) as $message
  | if $message | contains("@index") | not then [] else
      [$raw[] | objects | . as $item | (.createSurface | alt(null)) as $create | (if $create != null then $create else .updateComponents end) | dict | .surfaceId as $surface
       | (.components | rows) | .id as $id | to_entries[] | select((.value | type) == "object" and .value."@call" == "@index")
       | {surface: $surface, component: $id, property: .key, mode: "exact", expect: "null", error: (no_error + {category: "ExpressionError", message: $message})}] end;

def message_case($set; $held): # {steps} or {reason}
  (case_version | alt("1.0")) as $version
  | reduce message_steps[] as $step ({steps: [], held: $held};
      if .reason then . else
        ($step | raw_of_step | if type == "array" then . else [.] end) as $raw | ($step | error_of) as $error
        | ($step.expect | expected_surfaces) as $expected
        | (if $step | has("addCatalogPaths") then .held += [$step.addCatalogPaths[] | from_path($set; $version)[0]] else . end)
        | if $expected.reason then .reason = $expected.reason else
            .steps += [{messages: ($raw | map(tojson)), error: ($error | expected_error), surfaces: $expected.surfaces, allowed: ($step | allowed_of),
              catalogs: (if $step | has("addCatalogPaths") then .held else null end), values: ($error | scope_errors($raw))}] end
      end);

def strict_for:
  if has("strictMode") then .strictMode | truthy
  elif (.validationConfig | type) == "object" and (any(.validationConfig | (.allowOrphanComponents, .allowDanglingReferences, .allowMissingRoot); truthy) | not) then true
  else .action == "validate" end;

def has_template_row: # a surface is expected with a component that no message sent: NAME_0, a row of a template
  [all_messages[] | components_of | objects | .id] as $sent
  | any(message_steps[] | .expect | dict | .surfaces | dict | .[] | objects | .components | if type == "object" then keys_unsorted[] else (rows | objects | .id) end;
      (IN($sent[]) | not) and (tostring | test("\\A.+_[0-9]+\\z")));

def build_messages($set):
  . as {$case, $record} | ($case | for_case($set)) as $catalogs | ($case | message_case($set; $catalogs)) as $built
  | $record + {catalogs: $catalogs, expected: (if $case | has_template_row then "{\"rows\":true}" else null end)}
  | if $built.reason then notimpl($built.reason) else .steps = $built.steps | .strict = ($case | strict_for) end;

def build_renderer_data_model($set):
  . as {$case, $record} | [$case | all_messages[] | objects | .version | version_text | select(. != "1.0")] as $others
  | ($case | del(.expect) | message_case($set; [])) as $built
  | $record | if $others != [] then skip("a message of protocol version \($others | map(. // "None") | sort | .[0])")
    elif $built.reason then notimpl($built.reason)
    else . + {catalogs: ($case | for_case($set)), steps: $built.steps, strict: ($case | strict_for), expected: ($case.expect | tojson), version: ($case.args | dict | given("version"; "1.0") | version_text)} end;

def build_capabilities($set):
  . as {$case, $record} | ($case.args | dict) as $args | ($case.expect | dict) as $expect
  | $record | if ($args | given("version"; "1.0") | version_text) != "1.0" or ($expect | has("1.0") | not) then skip("protocol version \($args.version // "None")")
    else . + {catalogs: [$case | for_case($set)[] | if ($args.includeInlineCatalogs | truthy) and .inline then .definition = (.document | tojson) else . end], expected: ($expect | tojson), steps: [], strict: false} end;

# --- data_model

def data_ops: {get: "data_op_get", set: "data_op_set", delete: "data_op_delete", dispose: "data_op_dispose", mutate_input: "data_op_mutate_input"};
def data_types: {"": "data_type_any", list: "data_type_list", object: "data_type_object", map: "data_type_object"};

def build_data:
  . as {$case, $record}
  | [$case.steps | rows | if data_ops[.op // ""] == null then "data op \(.op // "None")" elif data_types[.expect_type // ""] == null then "data type \(.expect_type)" else empty end][0] as $reason
  | $record
  | if $case.name == "test_data_model_rejects_excessive_list_index" then
      skip("not applicable: 10,000 is the reference SDKs' own list index bound, not specification text (A2UI v1.0 states no bound); JUI declares listIndex (docs/limits.md) and refuses past it with DATA_ERROR, the refusal the case's other steps expect")
    else
      .initial = ({version: "1.0", createSurface: ({surfaceId: "data-model", catalogId: "data-model"} + (if $case.initial != null then {dataModel: $case.initial} else {} end))} | tojson)
      | .watch = ($case.watch | alt([]))
      | if $reason != null then notimpl($reason) else
          .strict = ($case | strict_for)
          | .steps = [$case.steps | rows | {op, path,
              message: (if .op | IN("set", "delete") then {version: "1.0", updateDataModel: {surfaceId: "data-model", path: (if .path != null then .path else "/" end), value}} | tojson else null end),
              expect: (if has("expect") then .expect | tojson else null end), expect_absent: (.expect_absent | truthy), expect_type: (.expect_type // ""),
              error: (.expect_error | expected_error), notified: .expect_notified, values: .expect_values}] end
    end;

# --- validate_common_type

def held_form($catalog): # a value as the protocol holds it
  if type == "array" then map(held_form($catalog))
  elif type != "object" then .
  elif (."@call" | type) == "string" and ."@call" != "@index" then {"@call": ."@call", args: (.args | alt({}) | held_form($catalog)), catalogId: given("catalogId"; $catalog)}
  elif has("@path") then .
  else with_entries(.key |= (if startswith("@@") then .[1:] else . end) | .value |= held_form($catalog)) end;

def common_context($definition; $surface): # of a value: {messages, surface}
  . as $value | {id: $surface, exists: true} as $exists
  | def created($components): [surface_message($surface; "basic"; {components: $components})];
  if $definition == "Extensions" then {messages: [surface_message($surface; "basic"; {metadata: {extensions: $value}})], surface: ($exists + {metadata: {extensions: $value}})}
  elif $definition == "ComponentId" then {id: $value, component: "Text", text: "x"} as $component | {messages: created([$component]), surface: ($exists + {components: [$component]})}
  elif $definition == "ComponentCommon" then
    (if type == "object" then . + {component: "Text", text: "x"} else . end) as $component
    | {messages: created([$component]), surface: ($exists + {components: [if type == "object" then $component | del(."@metadata") else null end]})}
  elif $definition == "FunctionResponse" then {messages: [{version: "1.0", agentFunctionResponse: $value}], surface: null}
  elif $definition == "IndexSystemFunction" then
    {messages: [surface_message($surface; "basic"; {dataModel: {items: [1]}, components: [{id: "root", component: "List", children: {componentId: "row", path: "/items"}}, {id: "row", component: "Text", text: $value}]})], surface: $exists}
  else
    [if type == "array" then .[] | strings elif type == "object" then .componentId | strings else empty end | {id: ., component: "Probe"}] as $others
    | def probes(form): [{id: "root", component: "Probe", value: ($value | form)}] + $others;
    {messages: [surface_message($surface; probe_name; {components: probes(.)})], surface: ($exists + {components: probes(held_form(probe_name))})}
  end;

def build_common_type($set):
  . as {$case, $record} | $case.definition as $definition
  | $record
  | if $definition == "Surface" then
      skip("not applicable: the Surface container is never sent: createSurface instantiates it and agent_to_renderer.json forbids the component type Surface, so JUI holds no Surface value to validate")
    elif $definition | IN("Extensions", "ComponentId", "ComponentCommon", "FunctionResponse", "IndexSystemFunction", "DynamicValue", "FunctionCall", "ChildList") | not then notimpl("common type \($definition)")
    else . + {strict: true,
      catalogs: [basic($set; "basic"; "1.0"), probe_catalog($definition), {id: "c", version: "1.0", document: {catalogId: "c", protocolVersion: "1.0", components: {}}}],
      steps: [$case.steps // [] | to_entries[] | (.value.expectError | expected_error) as $error | "s\(.key)" as $surface | .value.value | common_context($definition; $surface)
        | .surface as $expected | step_of(.messages; 7) | .error = $error | .surfaces = (if $error != null or $expected == null then [] else [$expected] end)]} end;

# --- from_json and the other actions on a catalog

def catalog_not_applicable: {
  to_json: "JUI never writes a catalog back out: its tables are compiled from the catalog file by tools/catalog/gen.sh and keep only what validation needs; inline catalogs are sent as the host's own text",
  round_trip: "JUI has no Catalog.toJson: its tables are compiled from the catalog file and keep only what validation needs",
  validation_schema: "JUI generates no validation schema: tools/catalog/gen.sh compiles the catalog into tables (conformance/README.md lets an SDK of another shape list the case as a divergence)",
  derive: "deriving a catalog is an agent SDK call (catalog pruning); a JUI renderer registers whole catalogs"};
def catalog_reasons: {
  test_v10_catalog_from_json_leaf_defs: "only pattern is missing: the tables check minimum, maximum and one level of nested object schemas (required, closed), but a string's pattern needs the regex of core/eval, which the protocol links once core's regex is split into its own library"};

def entry_names: if type == "object" then keys_unsorted else . // [] end;
def function_expectations: . as $listing | [entry_names[] | . as $name | (if ($listing | type) == "object" then $listing[$name] | dict else {} end)
  | [$name, (if has("returnType") then return_kinds[.returnType] as $kind | kinds | index($kind) else -1 end), (if has("allowedCallers") then callers[.allowedCallers] else -1 end)]];

def catalog_check($document; $id): # of the case
  (.expect | dict) as $expect | .expectError as $error
  | ($document | try (check_catalog($id; "1.0") | null) catch (if type == "object" then .catalog else error end)) as $refusal
  | {refusal: $refusal, refused: ($error != null), message: ($error | dict | .message), catalog_id: $expect.catalogId, version: ($expect.protocolVersion | version_text),
     components: (if $expect | has("components") then $expect.components | entry_names else null end), functions: (if $expect | has("functions") then $expect.functions | function_expectations else null end),
     builtin: ($expect.matchesBuiltinCatalog | truthy), metadata: [$expect.componentMetadata | dict | to_entries[] | [.key, (if .value != null then .value | tojson else null end)]],
     contained: (if $expect | has("selfContained") then ($document | is_self_contained) == $expect.selfContained | flag(1) else -1 end)};

def component_steps($id): # of expect
  [(["valid", .validComponents], ["invalid", .invalidComponents]) as [$word, $components] | $components // [] | to_entries[] | "\($word)_\(.key)" as $surface
   | step_of([surface_message($surface; $id; {components: [.value]})]; 7) | .error = (if $word == "valid" then null else no_error + {category: "ValidationError", surface_id: $surface} end)];

def build_catalog($set):
  . as {$case, $record} | ($case.expect | dict) as $expect | ($expect.protocolVersion | version_text) as $version
  | ([$expect | keys[] | select(IN("catalogId", "protocolVersion", "components", "functions", "matchesBuiltinCatalog", "selfContained", "validComponents", "invalidComponents", "componentMetadata") | not)][0]) as $extra
  | $record
  | if catalog_not_applicable[$case.action] then skip("not applicable: " + catalog_not_applicable[$case.action])
    elif $version != null and $version != "1.0" then skip("protocol version \($version) (the version the case expects the catalog to load with)")
    elif catalog_reasons[$case.name] then notimpl(catalog_reasons[$case.name])
    elif $extra != null then notimpl("expect key \($extra)")
    else
      (if $case | has("catalogPath") then $set.files[$case.catalogPath] else {document: $case.catalog, hash: null} end) as {$document, $hash}
      | ($case.catalogId | alt($document | dict | .catalogId)) as $id | ($case | catalog_check($document; $id)) as $check
      | . + {action: "catalog", strict: true, catalog: $check}
      + if $check.refusal != null then {catalogs: [], steps: []} else
          {catalogs: [{id: $id, version: "1.0", document: ($document | if $check.builtin then extend($set.extensions; $set.functions) else . end), hash: $hash},
                      {id: "other-catalog", version: "1.0", document: {catalogId: "other-catalog", components: {}}}],
           steps: ($expect | component_steps($id))} end
    end;

# --- select_catalog, evaluate_function, parse_expression_template, accessibility_check, measure_growth

def select_components: # of args
  [(.components | dict | to_entries[] | .key as $id | .value | del(.catalogId) + {id: $id} + (if has("catalogId") then {"@catalogId": .catalogId} else {} end)),
   (if has("functionCall") then {id: "probe", component: "Probe", "@catalogId": probe_name, value: .functionCall} else empty end),
   (.catalogs | dict | to_entries[] | select((.value | dict | .protocolVersion | version_text) as $version | $version != null and $version != "1.0") | {id: "uses_\(.key)", component: "Probe", "@catalogId": .key})];

def build_select:
  . as {$case, $record} | ($case.args | dict) as $args | ($args.surface | dict) as $surface | ($surface | given("id"; "main")) as $id | ($args | select_components) as $components
  | [$surface.supportedCatalogIds | rows | . as $name | {catalogId: $name} | inline_catalog($name; $args.catalogs | dict | .[$name] | dict | .protocolVersion | version_text | alt("1.0"))] as $catalogs
  | step_of([surface_message($id; $surface.defaultCatalogId; {}), {version: "1.0", updateComponents: {surfaceId: $id, components: $components}}]; 7)
  | .error = (if ($case.expectError | dict | .category) == "CatalogError" then $case.expectError | expected_error else null end)
  | .surfaces = (if $case | has("expectSelected") | not then [] else
      $components[-1] as $last | $case.expectSelected as $selected
      | (if $last.id == "probe" then {value: ($last.value + {catalogId: $selected})} else {"@catalogId": (if $selected == $surface.defaultCatalogId then null else $selected end)} end) as $wanted
      | [{id: $id, exists: true, components: [$wanted + {id: $last.id}], subset: true}] end)
  | . as $step | $record + {action: "validate", catalogs: ($catalogs + [probe_catalog("DynamicValue")]), steps: [$step], strict: false};

def build_evaluate($set):
  . as {$case, $record}
  | ({"@call": $case.function, args: ($case.args | alt({}))} + (if $case | has("catalogId") then {catalogId: $case.catalogId} else {} end)) as $call
  | ($case | has("surface") or has("catalogPaths")) as $own
  | (if $own then $case.surface | dict | with_entries(select(.key == "catalogId")) else {catalogId: "basic"} end) as $surface
  | (if $own then [$case.catalogPaths | rows | from_path($set; "1.0")[0]] else [basic($set; "basic"; "1.0")] end) as $catalogs
  | (surface_message("main"; $surface.catalogId; if $case | has("dataModel") then {dataModel: $case.dataModel} else {} end) | if $surface | has("catalogId") then . else del(.createSurface.catalogId) end) as $create
  | step_of([$create, {version: "1.0", updateComponents: {surfaceId: "main", components: [{id: "root", component: "Probe", "@catalogId": probe_name, value: $call}]}}]; 7)
  | if ($case.expectError | dict | .category) == "CatalogError" then .error = ($case.expectError | expected_error) else
      .values = [{surface: "main", component: "root", property: "value", expect: ($case.expect | tojson), error: ($case.expectError | value_error), call: ($call | tojson),
        mode: (if ($case.function | IN("required", "regex", "length", "numeric", "email")) and ($case.expect | type) == "boolean" then "validity" else "exact" end)}] end
  | . as $step | $record + {action: "validate", catalogs: ($catalogs + [probe_catalog("DynamicValue")]), steps: [$step], strict: true};

def template_part: if type != "object" then . elif has("path") then {"@path": .path} elif has("call") | not then error("a part has neither path nor call") else {"@call": .call, args: (.args | dict | map_values(template_part))} end;
def build_template($set):
  . as {$case, $record} | ($case | .expect_error | alt($case.expectError)) as $error
  | step_of([surface_message("main"; "basic"; {components: [{id: "root", component: "Text", text: {"@call": "formatString", args: {value: $case.input}}}]})]; -1)
  | if $error | truthy then .error = (no_error + {category: "ValidationError", code: "VALIDATION_FAILED", message: ($error | dict | .message)})
    else .values = [{surface: "main", component: "root", property: "text", mode: "parts", expect: ($case.expect // [] | map(template_part) | tojson), error: null}] end
  | . as $step | $record + {action: "validate", catalogs: [basic($set; "basic"; "1.0")], steps: [$step], strict: false};

def accessibility_reason: # of a tree: why the core cannot show it
  [to_entries[] | .key as $id | .value
   | ([keys[] | select(IN(accessibility_attributes[], core_attributes[]) | not)][0]) as $extra | given("role"; "none") as $role
   | if $extra != null then "the accessibility tree's \($extra) is not in the core's frame entries (core/a11y)"
     elif $role | IN(core_roles[]) | not then "the core has no \($role) role (sdk_role_*) for \($id)" else empty end][0];

def build_accessibility($set):
  . as {$case, $record}
  | (reduce ($case | all_messages[] | components_of | objects) as $component ({};
      ($component | given("@accessibility"; .accessibility)) as $attributes | if ($attributes | type) == "object" then .[$component.id | tostring] += ($attributes | keys_unsorted) else . end)) as $declared
  | [$case.steps | rows | [(.messages | alt([])), (.assertions | dict)]] as $steps
  | reduce (if $steps == [] then [[($case.messages | alt([])), ($case.assertions | dict)]] else $steps end)[] as [$raw, $assertions] ({surface: null, steps: [], core: false, reason: null};
      if .reason then . else
        ($raw | unbatched) as $messages | ($assertions.accessibilityTree | dict) as $tree
        | .surface = ([$messages[] | objects | .createSurface | objects | .surfaceId | strings] + [.surface])[0]
        | .reason = ($tree | accessibility_reason)
        | [$tree | to_entries[] | .key as $id | .value as $expected | [$expected | keys[] | select(IN(core_attributes[]) or (IN($declared[$id] // [] | .[]) | not))] as $inferred
           | {id: $id, "@accessibility": (($expected | with_entries(select(.key | IN($inferred[]) | not))) + (if $inferred == [] then {} else {"@core": (reduce $inferred[] as $key ({}; .[$key] = $expected[$key]))} end))}] as $components
        | .core = (.core or any($components[]; ."@accessibility" | has("@core")))
        | {id: .surface, exists: true, components: $components, accessibility: true} as $surface
        | .steps += [step_of($messages; -1) | .surfaces = [$surface]] end)
  | . as $built | $record | if $built.reason then notimpl($built.reason)
    else . + {action: "accessibility", catalogs: ($case | for_case($set)), steps: $built.steps, strict: false, expected: (if $built.core then "{\"rows\":true}" else null end)} end;

def build_scaling($set):
  . as {$case, $record} | $record
  | if $case.operation != "process_messages" then notimpl("timed operation \($case.operation)") else
      [$case.payload[] | if type == "string" then [., false, ""] else [.repeat, true, given("separator"; "")] end] as $pieces
      | ($case.sizes | max) as $size
      | ([$pieces[] | . as [$text, $repeat, $separator] | if $repeat then [range($size) | . as $number | $text | gsub("\\{i\\}"; "\($number)")] | join($separator) else $text end] | add | fromjson) as $messages
      | [$messages[] | .updateComponents | dict | .components | rows] as $components
      | ([0, ($components[] | to_entries[] | select(.key != "children") | .value | arrays | length)] | max) as $longest
      | ([$components[] | .id, (.children | rows | strings)] | map(strings) | unique | map(8 + utf8bytelength) | add // 0) as $need
      | if $need > 73728 then notimpl("\($need) bytes of component ids alive at once, past the componentIdBytes cap of 73728 (docs/limits.md, protocol_id_arena_bytes)")
        elif $longest >= 256 then notimpl("a static list of \($longest) entries is one property value of \($longest + 1) ops, past the declared valueOps cap of 256 (docs/limits.md, records_program_values)")
        else (($case.args | dict | .validation_config) == "relaxed") as $relaxed
        | . + {action: "scaling", catalogs: [$case.catalogPaths | rows | from_path($set; "1.0")[]], strict: $relaxed, steps: [],
               scaling: {pieces: $pieces, sizes: $case.sizes, max_ratio: $case.max_ratio, allowed: (if $relaxed then 7 else -1 end)}} end
    end;
