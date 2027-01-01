# conformance/tools/calls.jq: route_agent_function, dispatch_action and handle_rpc: the cases about functions and actions, as records (cases.jq).
include "gen";
include "cases";

def called_names: [.. | if type == "object" then ."@call" | strings elif type == "string" and contains("${") then "${" else empty end] | unique;
def without_unions: with_entries(select(.key | IN("anyComponent", "anyFunction") | not));
def functions_catalog($set; $id; $version; $functions): {id: $id, version: $version, document: ($set.basic + {catalogId: $id, components: [], functions: $functions, "$defs": ($set.basic."$defs" | dict | without_unions)})};
def delete_surface($surface): {version: "1.0", deleteSurface: {surfaceId: $surface}};
def update_data($surface; $path; $value): {version: "1.0", updateDataModel: {surfaceId: $surface, path: $path, value: $value}};
def text_at($key): if has($key) then .[$key] | tojson else null end;

# --- route_agent_function

def static_reason: "not applicable: the call is a static reference in the message, which a2ui_protocol.md (Execution boundary verification) has refused at message validation with VALIDATION_FAILED; the routing steps' EXPRESSION_ERROR is for dynamic references. The specification says both for this call, JUI follows the static rule (lead decision, as for functions evaluate_function)";
def route_reasons: {
  test_agent_routing_malformed_event_context_value: "not applicable: the context value {\"@unknown\": 1} breaks the single-@ directive rule (a2ui_protocol.md, Functions: a key matching ^@([^@]|$) that is not a directive is rejected by renderers and validators; common_types.json DynamicValue), so the message carrying the action is refused on arrival with VALIDATION_FAILED, as reserved_keys test_disallowed_unknown_single_at_key requires, and the action never reaches evaluation",
  test_agent_routing_non_json_argument_fails_locally: "not applicable: JUI receives a FunctionCall only as JSON text and its data model holds JSON values, so no argument can be NaN or an infinity",
  test_agent_routing_system_function_is_not_routed: static_reason,
  test_agent_routing_schema_only_function_with_invalid_arguments_is_not_sent: static_reason,
  test_agent_routing_failed_schema_only_argument_stops_enclosing_function: static_reason,
  test_agent_routing_agent_only_function_is_refused: static_reason,
  test_agent_routing_refused_call_in_action_is_expression_error: static_reason};

def route_catalog($set): # of an entry {catalogId, localFunctions, agentFunctions}
  ($set.basic.functions | dict) as $own
  | functions_catalog($set; .catalogId; "1.0";
      (reduce (.localFunctions | rows | select(in($own))) as $name ({}; .[$name] = $own[$name]))
      + (.agentFunctions | dict | map_values({type: "object", properties: {args: (.args | alt({type: "object"}))}}
          + (. as $spec | reduce ("returnType", "requiresUserActivation", "allowedCallers") as $key ({}; if $spec | has($key) then .[$key] = $spec[$key] else . end)))));

def route_probes($first): # of values
  {version: "1.0", updateComponents: {surfaceId: "main", components: [to_entries[] | {id: "p\($first + .key)", component: "Probe", "@catalogId": probe_name, value: .value}]}} | tojson;

def route_step($first; $catalog):
  {kind: "route_evaluate", as: {binding: "route_as_binding", check: "route_as_check", action: "route_as_action", event: "route_as_event"}[.as // "binding"],
   message: null, count: 0, keys: [], has_message: false, name: null, call: 0, answer: null,
   outbound: (if has("expectOutbound") then [.expectOutbound[] | {"@call": ."@call", catalogId: given("catalogId"; $catalog), args: (.args | alt({}))}] | tojson else null end),
   any_order: (.outboundInAnyOrder | truthy),
   errors: (if has("expectErrors") then [.expectErrors[] | . as $item | reduce ("code", "message", "functionCallId") as $key ({}; if $item | has($key) then .[$key] = $item[$key] else . end)] | tojson else null end),
   values: text_at("expectValues"), actions: text_at("expectActions"), rule: text_at("rule"), returns: text_at("expectReturns"), data: text_at("expectData"), inactive: (.inactive | truthy)}
  + if has("evaluate") then
      .evaluate as $held
      | if .as != "event" then {message: ([$held] | route_probes($first)), count: 1} else
          ($held.context | dict) as $context | ([$context[]] + (if $held | has("userMessage") then [$held.userMessage] else [] end)) as $values
          | {message: ($values | route_probes($first)), count: ($values | length), keys: ($context | keys_unsorted), has_message: ($held | has("userMessage")), name: $held.name} end
    elif has("respond") then {kind: "route_respond", call: (.respond | given("call"; 0)), answer: (.respond | if has("error") then {error} else {value} end | tojson)}
    elif has("updateData") then {kind: "route_update", message: (.updateData | update_data("main"; given("path"; "/"); .value) | tojson)}
    elif .cancelSurfaceCalls | truthy then {kind: "route_cancel"}
    else {kind: "route_delete", message: (delete_surface("main") | tojson)} end;

def build_route($set):
  . as {$case, $record} | ($case.surface | dict) as $surface | $record
  | if route_reasons[$case.name // ""] then skip(route_reasons[$case.name]) else
      (surface_message("main"; $surface.catalogId; {}) | if $surface | has("catalogId") then . else del(.createSurface.catalogId) end) as $create
      | (reduce ($case.steps | rows) as $step ({first: 0, steps: []}; .first as $first | ($step | route_step($first; $surface.catalogId)) as $built | .first += $built.count | .steps += [$built]) | .steps) as $steps
      | . + {action: "route", catalogs: [($case.catalogs | rows | route_catalog($set)), probe_catalog("DynamicValue")], strict: false,
             route: {steps: $steps, listener: (($surface | given("outboundListener"; true)) != false),
               setup: [$create, (if $case | has("dataModel") then update_data("main"; "/"; $case.dataModel) else empty end) | tojson],
               locals: [$case.catalogs | rows | "\(.catalogId) \(.localFunctions // [] | join(" "))"], doubles: ($case.doubles // [])}}
    end;
def routed($set; $routed): {case: $routed, record: (.record | .action = "route_agent_function")} | build_route($set);

# --- dispatch_action

def dispatch_old: # an action of v0.9
  if (.event | type) != "object" then has("functionCall") | not else any(.event.context | dict | .[]; type == "object" and (has("path") or has("call"))) end;
def dispatch_components($source; $scope): # of an action
  . as $action
  | [{id: "root", component: "Column", children: (if $scope == null then [$source] else {componentId: $source, path: ($scope | split("/") | .[:-1] | join("/") | alt("/"))} end)},
     {id: $source, component: "Button", child: "dispatch_label", action: $action}, {id: "dispatch_label", component: "Text", text: "Go"}];

def dispatch_doubles: # of the case
  . as $case | .actionPayload.functionCall | (.args | dict) as $args
  | if ."@call" == "incrementCounter" then
      ($args | given("path"; "/count")) as $path | ($case.dataModel | dict | given($path | gsub("^/+|/+$"; ""); 0)) as $current
      | [{name: "incrementCounter", effect: (update_data("main"; $path; $current + ($args | given("step"; 1))) | tojson), code: null, message: null}]
    elif ."@call" == "failingAction" then [{name: "failingAction", effect: null, code: "EXECUTION_ERROR", message: "Action execution failed."}]
    else [] end;

def build_dispatch($set):
  . as {$case, $record} | ($case.actionPayload | dict) as $payload
  | if ($case | case_version) == null and ($payload | dispatch_old) then
      $record | skip("protocol version 0.9: a v0.9 action: a bare name shorthand or a context value bound with a v0.9 path or call key, which A2UI v1.0 reads as a literal object")
    elif ($payload | has("functionCall")) and ($case | has("metadata") | not) then
      ($case | dispatch_doubles) as $doubles
      | routed($set; {name: $case.name, catalogs: [{catalogId: "dispatch_catalog", localFunctions: ["openUrl"], agentFunctions: ([$doubles[] | {(.name): {returnType: "void"}}] | add // {})}],
          surface: {catalogId: "dispatch_catalog"}, doubles: $doubles,
          steps: [{evaluate: $payload.functionCall, as: "action", inactive: ($case.userActivation == false), expectErrors: (if $case | has("expectError") then [$case.expectError | del(.surfaceId)] else [] end)}
            + if $case | has("expectDataModel") then {expectData: $case.expectDataModel} else {} end]}
          + if $case | has("dataModel") then {dataModel: $case.dataModel} else {} end)
    elif ($payload.event | dict | (.name | type) != "string" or (given("userMessage"; "") | type) != "string") then
      $record | skip("not applicable: the case dispatches an action no A2UI v1.0 message can carry (an event without a string name, or a userMessage that is not a DynamicString); common_types.json Action makes such a message invalid, so a renderer refuses it on arrival with VALIDATION_FAILED (a2ui_protocol.md, Validation) and never holds the action to dispatch")
    else
      ($case | given("surfaceId"; "main")) as $surface | ($case | given("sourceComponentId"; "dispatch_button")) as $source
      | $record + {action: "dispatch", catalogs: [basic($set; $set.basic_id; "1.0")], strict: true,
          steps: [step_of([surface_message($surface; $set.basic_id; if $case | has("dataModel") then {dataModel: $case.dataModel} else {} end),
            {version: "1.0", updateComponents: {surfaceId: $surface, components: ($payload | dispatch_components($source; $case.scope))}}]; -1)],
          expected: ({surface: $surface, source: $source, scope: ($case.scope // ""), dispatched: $case.expectDispatched, metadata: ($case | text_at("metadata")), refused: ($case | has("expectError"))} | tojson)}
    end;

# --- handle_rpc

def value_ops: # a value as the operations that build it: [operation, text, number, count]
  if . == null then ["null", null, 0, 0] elif type == "boolean" then [tostring, null, 0, 0]
  elif type == "number" then ["number", null, ., 0] elif type == "string" then ["string", ., 0, 0]
  elif type == "array" then (.[] | value_ops), ["list", null, 0, length]
  else (to_entries[] | ["string", .key, 0, 0], (.value | value_ops)), ["object", null, 0, length] end;

def rpc_values: {playMedia: {playing: true, timestamp: 0}, openExternalUrl: {opened: true}, syncState: null, agentSecret: "AGENT_OK", secretRendererOnly: "SECRET"};
def rpc_failures: {failingFunction: "An error occurred during function execution."};

def rpc_catalogs($set; $primary; $version; $components): # of args
  reduce (.functionMetadata | dict | to_entries[]) as $entry ({($primary): {}};
    $entry.value as $meta | .[$meta.catalogId | alt($primary)][$entry.key] = {allowedCallers: ($meta | given("allowedCallers"; "rendererOrAgent")), properties: {args: ($meta.schema | alt($meta.parameters) | alt({type: "object"}))}})
  | .basic //= {}
  | [to_entries[] | .key as $id | ((if $id == "basic" then $set.basic.functions | dict else {} end) + .value) as $functions
     | if $id == "basic" and $components then {id: $id, version: $version, document: ($set.basic + {catalogId: $id, functions: $functions})} else functions_catalog($set; $id; $version; $functions) end];

def rpc_inbound($message): # of the case: {error}, {rpc} or {reason}
  (.expect | dict) as $expect | ($expect.response | dict | .rendererFunctionResponse | dict) as $body
  | ($message.callRendererFunction | dict | .callFunction | dict) as $call | ($call | called_names) as $names | ($names | index("renderTemplate") != null) as $templated
  | ($call."@call" // "") as $name | ((if $templated then $names - ["${"] else $names end) - ["echoArgs", "agentSecret", "renderTemplate", "tagValue"] == []) as $evaluate
  | if (.expectError | truthy) or ($expect | has("error")) then {error: (.expectError | alt($expect.error) | expected_error)}
    elif ($body | has("error")) and (rpc_failures | has($name) | not) and ($templated | not) then {error: (no_error + {code: $body.error.code, function_call_id: $body.functionCallId})}
    elif $expect.response == null then {error: null}
    elif ($evaluate | not) and (($call.args | tojson | contains("@path") or contains("@call") or contains("${")) or ((rpc_values | has($name) | not) and (rpc_failures | has($name) | not))) then
      {reason: "the answer needs function evaluation of the call's arguments (core lane)"}
    else {rpc: {message: ($message | tojson), mock: (if rpc_values | has($name) then [rpc_values[$name] | value_ops] else [] end), mock_error: rpc_failures[$name], response: ($expect.response | tojson), evaluate: $evaluate}} end;

def rpc_outbound($primary): # of the case
  .args as $args | $args.outboundCall as $outbound | ($outbound.callFunction | dict) as $call | ($call.args | alt({})) as $given
  | {rpc: {call_id: $outbound.functionCallId, call: [$given | value_ops], function: $call."@call",
       outbound: ({version: "1.0", callAgentFunction: {surfaceId: $outbound.surfaceId, functionCallId: $outbound.functionCallId, callFunction: {"@call": $call."@call", catalogId: $primary, args: $given}}} | tojson),
       second: ($args | has("secondOutboundCall")), after: "rpc_after_\($args.afterCall // "none")", cancel: (delete_surface($outbound.surfaceId) | tojson),
       inbound: (if ($args.lateInboundResponse | truthy) or ($args | has("inboundResponse")) then $args.lateInboundResponse | alt($args.inboundResponse) | tojson else null end),
       result: (.expect | dict | .result | tojson), late: ($args.lateInboundResponse != null)}};

def rpc_answer: if has("inboundResponseValue") then {value: .inboundResponseValue} else {error: .inboundResponseError} end;

def rpc_binding($set):
  . as {$case} | $case.args.uiBindingScenario as $scenario | ($case.expect | dict) as $expect | $expect.outboundCall.callAgentFunction.callFunction as $outbound | ($expect | has("validationResult")) as $checked
  | ($scenario.observe | alt({componentId: ($scenario.component | dict | .id), property: "text"})) as $observe
  | routed($set; {name: $case.name, catalogs: [{catalogId: $scenario.catalogId, localFunctions: []}], surface: {catalogId: $scenario.catalogId},
      steps: [(if $checked then $scenario.component.checks[0] as $rule | {evaluate: $rule.condition, as: "check", rule: $rule, expectOutbound: [$outbound]}
               else {evaluate: ([$scenario.components | alt([$scenario.component]) | .[] | select(.id == $observe.componentId) | .[$observe.property]][0]), expectOutbound: [$outbound], expectValues: [$expect.initialValue]} end),
              ({respond: ({call: 0} + ($scenario | rpc_answer)), expectValues: [if $checked then $expect.validationResult else $expect.resolvedValue end]}
               + if $expect | has("surfaceError") then {expectErrors: [$expect.surfaceError]} else {} end)]});

def rpc_action($set):
  . as {$case} | $case.args.uiActionFallbackScenario as $scenario | ($case.expect | dict) as $expect | ($scenario.localFunctions | dict) as $locals
  | routed($set; {name: $case.name, surface: {catalogId: $scenario.catalogId},
      catalogs: [{catalogId: $scenario.catalogId, localFunctions: [], agentFunctions: ($locals | map_values({returnType: given("returnType"; "any")}))}],
      doubles: [$locals | to_entries[] | (.value.effect | dict | .setData) as $written
        | {name: .key, effect: (if $written | truthy then update_data("main"; $written.path; $written.value) | tojson else null end), code: null, message: null}],
      steps: [{evaluate: $scenario.actionPayload.functionCall, as: "action", expectOutbound: [$expect.outboundCall.callAgentFunction.callFunction]},
              ({respond: ({call: 0} + ($scenario | rpc_answer)), expectReturns: (if $expect | has("result") then [$expect.result] else [] end)}
               + (if $expect | has("surfaceError") then {expectErrors: [$expect.surfaceError]} else {} end) + (if $expect | has("dataModel") then {expectData: $expect.dataModel} else {} end))]});

def build_rpc($set):
  . as {$case, $record} | ($case.args | dict) as $args | $args.message as $message | $args.outboundCall as $outbound
  | def named($key): ($args | has($key)) or ($outbound | dict | has($key));
  if $args | has("uiBindingScenario") then rpc_binding($set)
  elif $args | has("uiActionFallbackScenario") then rpc_action($set)
  elif named("timeoutMs") then $record | skip("not applicable: A2UI v1.0 sets no timeout for callAgentFunction and has no TIMEOUT error code; the protocol keeps a call pending until an answer, a deleteSurface or a close")
  elif named("outboundListener") then $record | skip("not applicable: A2UI v1.0 has no NO_LISTENER error code, and a missing listener is a transport condition: the protocol always writes callAgentFunction to its JSON outbox")
  else
    ($message | dict | .callRendererFunction | dict | .callFunction | dict | .catalogId) as $named
    | ($case.expect | dict | .response | dict | .rendererFunctionResponse | dict | .error | dict | .message // "" | contains("Catalog not found")) as $lost
    | ($args.catalogId | alt(if $lost then null else $named end) | alt($outbound | dict | .callFunction | dict | .catalogId) | alt("basic")) as $primary
    | ($args.catalogVersion | alt($case.catalog | dict | .protocolVersion) | version_text | alt("1.0")) as $version
    | ($case | if $outbound | truthy then rpc_outbound($primary) else rpc_inbound($message) end) as $built
    | [$args.surfaceId | alt($outbound | dict | .surfaceId) | strings | surface_message(.; $primary; if ($args.dataModel | type) == "object" then {dataModel: $args.dataModel} else {} end)] as $setup
    | $record
    | if $built.reason then notimpl($built.reason) else
        . + {catalogs: ($args | rpc_catalogs($set; $primary; $version; $message | dict | called_names | index("renderTemplate") != null)), strict: true}
        + if $built.rpc then {action: "rpc", rpc: $built.rpc, steps: [step_of($setup; -1)]} else {steps: [step_of($setup + [$message]; -1) | .error = $built.error]} end
      end
  end;
