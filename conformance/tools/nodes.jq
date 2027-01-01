# conformance/tools/nodes.jq: resolve_nodes and render_surface: the cases about the tree of a surface, as records (cases.jq).
include "gen";
include "cases";

def only_key($key): type == "object" and keys == [$key];

def node_component: if has("metadata") then del(.metadata) + {"@metadata": .metadata} else . end;

def node_parent: # of a place such as root/children/0
  split("/") | (if length > 1 and (.[-1] | test("\\A[0-9]+\\z")) then .[:-1] else . end) | if length > 1 then .[:-1] | join("/") else null end;
def node_order: # of places: parents first, the children of one in their order
  . as $places | {order: [.[] | select(node_parent == null)], at: 0}
  | until(.at >= (.order | length); .order[.at] as $parent
      | .order += ([$places[] | select(node_parent == $parent)] | sort_by(last_part | if test("\\A[0-9]+\\z") then tonumber else 0 end)) | .at += 1) | .order;

def node_reference: if type == "array" then length > 0 and all(.[]; node_reference) else only_key("node") end;
def node_entry($parent):
  (.props | dict) as $props
  | {parent: $parent,
     props: [$props | to_entries[] | select(.value | (only_key("action") or node_reference) | not)
       | if (.value | type) == "object" and (.value | keys) == ["value", "writable"] then {name: .key, value: .value.value, bound: .value.writable} else {name: .key, value: .value} end],
     actions: [$props | to_entries[] | select(.value | only_key("action")) | .key]}
    + ([(["component_id", "id"], ["type", "type"], ["data_path", "data"], ["metadata", "metadata"]) as [$key, $name] | select(has($key)) | {($name): .[$key]}] | add // {});

def node_expect: # of expect: {spec, places}
  dict | (.nodes | dict) as $nodes | ($nodes | keys_unsorted | node_order) as $order
  | ($order | to_entries | map({(.value): .key}) | add // {}) as $places
  | {places: $places,
     spec: ({nodes: [$order[] | . as $place | node_parent as $parent | $nodes[$place] | dict | node_entry(if $parent == null then -1 else $places[$parent] // -1 end)],
             emissions: [(.emissions | dict) as $counts | $order[] | $counts[.] // 0],
             metadata: [(.metadata_emissions | dict) as $counts | $order[] | $counts[.] // 0],
             same: [.same_nodes | rows | $places[.] | values],
             data: [.data | dict | to_entries[] | {path: .key, value: .value}]}
            + if has("created_emissions") then {created: [.created_emissions as $counts | $order[] | $counts[.]]} else {} end)};

def node_messages:
  if .op == "update_components" then [{version: "1.0", updateComponents: {surfaceId: "s", components: [.components[] | node_component]}}]
  elif .op == "set_data" then [{version: "1.0", updateDataModel: ({surfaceId: "s", value} + if .path != null then {path} else {} end)}]
  elif .op == "process_messages" then .messages // []
  else [] end;

def node_write($places): {node: ($places[.node] // -1), property, value: (.value | tojson)};
def node_invoke($places):
  (.expect | dict | .events | if (rows | 1) == 1 and length == 1 then .[0] else {} end) as $event
  | {node: ($places[.node] // -1), metadata: (if has("metadata") then .metadata | tojson else null end), refused: false,
     dispatched: {name: $event.name, sourceComponentId: $event.source_component_id, context: ($event.context | dict), metadata: $event.metadata}};

def boolean_schema: type == "object" and (.type == "boolean" or (."$ref" // "" | tostring | endswith("/DynamicBoolean")) or any((.oneOf, .anyOf) | rows; boolean_schema));
def node_booleans: # of a catalog: the boolean properties of each component
  [.document | dict | .components | dict | to_entries[] | select((.value | type) == "object")
   | {(.key): [.value.properties | dict | to_entries[] | select(.value | boolean_schema) | .key]} | select(.[] != [])] | add // {};

def node_reason:
  [.steps | rows | .op | select(IN("update_components", "set_data", "process_messages", "write", "invoke") | not)
   | {remove_component: "A2UI v1.0 has no message that removes one component definition", dispose: "disposing a resolver is an SDK call; JUI's tree lives as long as its surface"}[.] // "operation \(.)"][0];

def build_nodes($set):
  . as {$case, $record} | ($case | node_reason) as $reason | $record
  | if $reason != null then notimpl($reason) else
      $set.fixtures[$case.fixture] as $fixture | ($fixture.catalog | alt("../" + basic_path) | fixture_path | from_path($set; "1.0")[0]) as $catalog
      | (if $fixture.surface == false then [] else
          [{version: "1.0", createSurface: ({surfaceId: "s", catalogId: $catalog.id} + (if $fixture.data | truthy then {dataModel: $fixture.data} else {} end)
            + (if $fixture.components | truthy then {components: [$fixture.components[] | node_component]} else {} end))}] end) as $setup
      | ($case.expect | node_expect) as $first
      | reduce ($case.steps | rows) as $step ({places: $first.places, steps: [step_of($setup; -1)], specs: [$first.spec]};
          ($step.expect | node_expect) as $expect | .places as $before
          | .steps += [step_of($step | node_messages; -1)]
          | .specs += [$expect.spec + (if $step.op == "write" then {write: ($step | node_write($before))} elif $step.op == "invoke" then {invoke: ($step | node_invoke($before))} else {} end)]
          | .places = $expect.places)
      | . as $built | $record + {action: "nodes", catalogs: [$catalog], steps: $built.steps, strict: true, expected: ({surface: "s", booleans: ($catalog | node_booleans), steps: $built.specs} | tojson)}
    end;

# --- render_surface

def view_flat: # of a tree: {nodes: [[node, parent, place]], places}
  {nodes: [[., -1, "root"]], places: {}, at: 0}
  | until(.at >= (.nodes | length);
      .at as $at | .nodes[$at] as [$node, $parent, $place] | (.nodes | length) as $next | ($node.children // []) as $children
      | .places[$place] = $at
      | .nodes += [$children | to_entries[] | [.value, $at, "\($place)/children/\(.key)"]]
      | if ($children | length) == 1 then .places["\($place)/child"] = $next else . end | .at += 1);

def view_entry($parent):
  {parent: $parent, props: [to_entries[] | select(.key | IN("id", "type", "children", "state", "occupiesLayout") | not) | {name: .key, value: .value}], actions: []}
  + (if has("id") then {id} else {} end) + (if has("type") then {type} else {} end)
  + (if has("state") then {pending: (.state == "pending")} else {} end) + (if has("occupiesLayout") then {occupies: .occupiesLayout} else {} end);

def view_errors: # the texts that the outbound errors of a step hold, or null where the step does not give them
  [.expectOutbound | rows | .error] as $errors
  | if (has("expectOutbound") | not) and .expectErrors == [] then []
    elif $errors == [] or any($errors[]; type != "object") or ($errors | length) != (given("expectErrors"; $errors) | length) then null
    else [$errors[] | [to_entries[] | select(.value | type == "string") | {(.key): .value} | tojson | .[1:-1]]] end;

def view_target($id): [all_messages[] | objects | (.createSurface, .updateComponents) | objects | .components | rows | select(.id == $id)][0] // {};

def view_gesture_actions:
  .expectOutbound as $outbound | .expectActions as $actions
  | if $outbound | truthy | not then $actions
    elif ($outbound | type) != "array" or ($actions | type) != "array" or ($outbound | length) != ($actions | length) then null
    else
      [[$outbound, $actions] | transpose[] | . as [$item, $expected]
       | (if ($item | type) == "object" and (($item | keys) - ["version", "action"]) == [] then $item.action else null end) as $action
       | if ($action | type) != "object" or ($expected | type) != "object" or ($item | given("version"; "1.0")) != "1.0" then null
         elif any($action | to_entries[]; . as $one | ($expected | has($one.key)) and $expected[$one.key] != $one.value) then null
         else $expected + $action end]
      | if any(.[]; . == null) then null else . end
    end;

def view_reasons: {
  programmatic_invoke: "a programmatic invoke is an SDK call; JUI runs an action only from user input",
  unmount_surface: "unmounting a view is a UI framework call; JUI's tree lives as long as its surface",
  checks: "a node's validation state (isValid, validationErrors) is the component's, read through @checks, which the runner does not yet expose per node"};
def view_core: {
  accessibility_attributes_and_implicit_label_override: "the core does not name a button, link, tab, menu item, option or tree item without a name from its content (core/components/basic/src/controls.c gives Button sdk_slot_count; core/frame/src/names.c names only menu, group and dialog triggers; #544 would cost +560 stripped bytes on arm64_android and +212 gz bytes on wasm32)"};

def view_step_reason($case):
  . as $step | [.expectViewTree | dict | view_flat.nodes[][0]] as $nodes | (.expectAccessibilityTree | dict | accessibility_reason) as $accessibility
  | ([.op, (keys_unsorted[] | select(startswith("expect") and (IN("expectViewTree", "expectDataModel", "expectOutbound", "expectSameViewIdentity", "expectNewViewIdentity", "expectThemeAbsent",
       "expectErrors", "expectDisposedNodes", "expectSurfaceRemoved", "expectActiveSubscriptions", "expectActions", "expectAccessibilityTree") | not))) | strings | view_reasons[.] | values][0]) as $known
  | [$nodes[] | given("state"; "pending") | select(IN("pending", "resolved", "unknown-type", "cyclic") | not)] as $states
  | if .op == "user_input" and ($case | view_target($step.targetNode) | has("value") | not) then
      "the input changes the component's own state (a selected tab), not a bound value; the runner writes inputs through a value binding only"
    elif $known != null then $known
    elif $accessibility != null then $accessibility
    elif any($nodes[]; has("isValid") or has("validationErrors") or has("validationResults")) then view_reasons.checks
    elif $states != [] then "a node state the core does not report (\($states[0]))"
    elif given("expectActiveSubscriptions"; 0) != 0 then "a non-zero listener count is an SDK's reactive bookkeeping; the core re-reads a mounted node's bindings each frame"
    elif (.expectErrors | truthy) and view_errors == null then "the errors a step expects come without their outbound error messages"
    elif (.expectOutbound | truthy) and (.op == "user_gesture" and has("expectActions") and view_gesture_actions != null | not) and (.op != "process_messages" or view_errors == null) then
      "the outbound messages of this step are neither errors nor the actions of a gesture"
    else empty end;
def view_reason: . as $case | if view_core[.name // ""] then view_core[.name] else [.steps | rows | view_step_reason($case)][0] end;

def view_expect:
  (.expectViewTree | dict | view_flat) as {$nodes, $places}
  | [.messages | rows | objects | .createSurface | dict | .theme | dict | keys_unsorted[]] as $themes
  | {nodes: (if has("expectViewTree") then [$nodes[] | . as [$node, $parent] | $node | view_entry($parent)] else null end),
     same: [.expectSameViewIdentity | rows | $places[.] | values], fresh: [.expectNewViewIdentity | rows | $places[.] | values],
     data: (if has("expectDataModel") then [{path: "", value: .expectDataModel}] else [] end), silent: (.expectOutbound == []), errors: (if .op == "process_messages" then view_errors else null end)}
  + (if (.expectThemeAbsent | truthy) and $themes != [] then {absent: $themes[0]} else {} end)
  + (if has("expectAccessibilityTree") then
       {a11y: [.expectAccessibilityTree | to_entries[] | .key as $id | .value | with_entries(select(.key | IN("label", "role", "checked"))) as $core
          | {id: $id, model: with_entries(select(.key | IN("label", "role", "checked") | not))} + if $core == {} then {} else {core: $core} end]} else {} end)
  + (if .op == "user_gesture" then {tap: .targetNode} else {} end)
  + (if has("expectActions") then {actions: (if .op == "user_gesture" then view_gesture_actions else .expectActions end)} else {} end)
  + {gone: (.expectDisposedNodes // []), removed: ((.expectSurfaceRemoved | truthy) or .expectActiveSubscriptions == 0)}
  + (if .op == "user_input" then {input: {id: .targetNode, property: "value", value: (.inputValue | tojson)}} else {} end);

def increment_function: {type: "object", allowedCallers: "rendererOnly", properties: {"@call": {const: "incrementCounter"},
  args: {type: "object", properties: {path: {type: "string"}, step: {type: "number"}, amount: {type: "number"}}}}, required: ["@call"]};
def uses_increment: # the case calls incrementCounter, and none of its catalogs declares it
  (any(.catalogs | rows; dict | given("catalogSchema"; .) | dict | .functions | dict | has("incrementCounter")) | not)
  and any(all_messages[] | .. | objects; ."@call" == "incrementCounter");
def with_increment: # a catalog; its hash is a made-up one
  .document |= (.functions.incrementCounter = increment_function | if (."$defs".anyFunction.oneOf | type) == "array" then ."$defs".anyFunction.oneOf += [{"$ref": "#/functions/incrementCounter"}] else . end)
  | .hash = "696e6372656d656e";

def build_view($set):
  . as {$case, $record} | ($case | view_reason) as $reason | [$case.steps | rows | .expectErrors | rows | .code] as $codes | ($case | uses_increment) as $increment
  | $record
  | if any($case.steps | rows; .op == "unmount_surface") then
      skip("not applicable: unmount_surface is a UI framework's view call with no A2UI message; a JUI surface has no view apart from itself, and its mounted nodes go with deleteSurface (delete_surface_unmounts_view)")
    elif $reason != null then notimpl($reason) else
      [$case | for_case($set)[]
       | if .id == $set.basic_id and ($codes | index("UNKNOWN_COMPONENT_TYPE")) != null then {catalogId: $set.basic_id} | inline_catalog($set.basic_id; "1.0") else . end
       | if $increment and .id == $set.basic_id and .document != null then with_increment else . end] as $catalogs
      | ([$case | all_messages[] | objects | .createSurface | objects | .surfaceId] | if . == [] then "main" else .[0] end) as $surface
      | (2 + 1 + ($codes | index("CYCLIC_REFERENCE") != null | flag(8))) as $allowed
      | . + {action: "nodes", catalogs: $catalogs, strict: ($case | given("strictMode"; true)), steps: [$case.steps | rows | step_of(node_messages; $allowed)],
             expected: ({surface: $surface, booleans: ([$catalogs[] | node_booleans] | add // {}), steps: [$case.steps | rows | view_expect]} + (if $increment then {increment: true} else {} end) | tojson)}
    end;
