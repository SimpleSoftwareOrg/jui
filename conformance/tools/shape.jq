# conformance/tools/shape.jq: which kind of value each field of a case must hold. The readers in cases.jq, nodes.jq and calls.jq pass over what is not
# there, so a value of the wrong kind would pass over in silence too: a case without its catalog, or with no steps, would count as passed. check_shape stops
# at it, with the name of the case. What a message holds is not looked at: a case may send a wrong one on purpose. null counts as not there.
# A shape is a kind, or {kind, fields} for the fields of an object, or {kind, each} for what a list or an object of any names holds;
# needs names a field that an object must have.
include "gen";

def one($kind; $fields): {kind: $kind, fields: $fields};
def each($kind; $shape): {kind: $kind, each: $shape};
def texts: each("list"; "text");
def objects_by_name: each("object"; "object");
def typed($kinds): reduce $kinds[] as [$kind, $names] ({}; reduce ($names / " ")[] as $name (.; .[$name] = $kind));

def error_shape($action): one((if $action == "validate" then "object|text" else "object" end); # a step of validate may name the message alone
   typed([["text", "category code message surfaceId path functionCallId"]]) + {rendererError: one("object"; {error: "object"})});
def surfaces_shape: {surfaces: each("object"; one("object"; typed([["flag", "exists sendDataModel"], ["object", "metadata"]]) + {components: each("list|object"; one("object"; {id: "text"}))}))};
def sent_shape($action): {messages: {kind: "list|object", fields: {messages: "list"}, needs: "messages"}, payload: "list", addCatalogPaths: texts, catalogPaths: texts, expectError: error_shape($action), expect_error: error_shape($action),
  validationConfig: one("object"; typed([["flag", "allowOrphanComponents allowDanglingReferences allowMissingRoot"]])),
  assertions: one("object"; {accessibilityTree: each("object"; one("object"; {role: "text"}))})};

def nodes_shape: one("object"; {nodes: each("object"; one("object"; typed([["text", "component_id type data_path"], ["object", "props"]]))), emissions: each("object"; "number"),
  metadata_emissions: each("object"; "number"), created_emissions: each("object"; "number"), same_nodes: texts, data: "object", events: each("list"; "object")});
def part_shape: {kind: "object|text|number|flag", fields: {path: "text", call: "text", args: {kind: "object", each: "part"}}};
def view_shape: {kind: "object", fields: (typed([["text", "id type state"], ["flag", "occupiesLayout"]]) + {children: {kind: "list", each: "view"}})};
def catalog_shape: one("object"; typed([["text", "catalogId"], ["text|number", "protocolVersion"], ["list|object", "components functions"], ["list", "validComponents invalidComponents"],
  ["flag", "selfContained matchesBuiltinCatalog"], ["object", "componentMetadata"]]));
def expect_shape($action): {process_messages: one("object"; surfaces_shape), validate: one("object"; surfaces_shape), get_renderer_data_model: "object", get_renderer_capabilities: "object",
  resolve_nodes: nodes_shape, from_json: catalog_shape, parse_expression_template: each("list"; "part"),
  handle_rpc: one("object"; typed([["object", "error surfaceError"]]) + {response: one("object"; {rendererFunctionResponse: one("object"; {error: "object"})}),
    outboundCall: one("object"; {callAgentFunction: one("object"; {callFunction: "object"})})})}[$action // ""] // "any";

def answer_shape: {inboundResponseError: "object"};
def rpc_shape: typed([["text", "catalogId surfaceId afterCall"], ["text|number", "catalogVersion"], ["object", "inboundResponse lateInboundResponse secondOutboundCall"]])
  + {functionMetadata: each("object"; one("object"; typed([["text", "catalogId allowedCallers"], ["object", "schema parameters"]]))),
     message: one("object"; {callRendererFunction: one("object"; {callFunction: "object"})}),
     outboundCall: one("object"; typed([["text", "surfaceId functionCallId"]]) + {callFunction: one("object"; {"@call": "text"})}),
     uiBindingScenario: one("object"; answer_shape + {catalogId: "text", components: each("list"; "object"), component: one("object"; {id: "text", checks: each("list"; "object")}),
       observe: one("object"; typed([["text", "componentId property"]]))}),
     uiActionFallbackScenario: one("object"; answer_shape + {catalogId: "text", actionPayload: one("object"; {functionCall: "object"}),
       localFunctions: each("object"; one("object"; {returnType: "text", effect: one("object"; {setData: "object"})}))})};
def args_shape($action): one("object"; {handle_rpc: rpc_shape, get_renderer_capabilities: typed([["flag", "includeInlineCatalogs"], ["text|number", "version"]]),
  get_renderer_data_model: typed([["text|number", "version"]]), measure_growth: typed([["text", "validation_config"]]),
  select_catalog: {components: objects_by_name, catalogs: objects_by_name, functionCall: "object",
    surface: one("object"; typed([["text", "id defaultCatalogId"]]) + {supportedCatalogIds: texts})}}[$action // ""] // {});

def step_shape($action): one("object"; sent_shape($action) + {expect: expect_shape($action), expectErrors: each("list"; "object"), expect_notified: texts, expectSameViewIdentity: texts,
  expectNewViewIdentity: texts, expectDisposedNodes: texts, expectAccessibilityTree: objects_by_name, expectViewTree: "view", respond: one("object"; {call: "number"}), evaluate: one("object|list|text|number|flag"; {context: "object"}), updateData: one("object"; {path: "text"})}
  + typed([["text", "op path node property component_id as expect_type targetNode"], ["list", "components expectOutbound expectValues expectActions expectReturns"],
    ["flag", "cancelSurfaceCalls deleteSurface outboundInAnyOrder inactive expect_absent expectSurfaceRemoved expectThemeAbsent userActivation"], ["object", "expect_values"], ["number", "expectActiveSubscriptions"]]));
def case_shape($action): one("object"; sent_shape($action) + {args: args_shape($action), expect: expect_shape($action), steps: each("list"; step_shape($action)), watch: texts, sizes: each("list"; "number"),
  catalog: one("object"; typed([["text", "catalogId"], ["text|number", "protocolVersion"], ["object", "catalogSchema"]])),
  catalogs: each("list"; one("object"; {catalogId: "text", protocolVersion: "text|number", catalogSchema: "object", components: each("object"; one("object"; {properties: "object"})), localFunctions: texts, agentFunctions: objects_by_name})),
  surface: one("object"; {catalogId: "text", outboundListener: "flag"}), actionPayload: one("object"; {event: one("object"; {context: "object"}), functionCall: one("object"; {args: "object"})}), expectDispatched: "object", dataModel: (if $action == "dispatch_action" then "object" else "any" end)}
  + typed([["text", "name action catalogPath catalogId fixture definition function input operation scope surfaceId sourceComponentId expectSelected"], ["text|number", "protocolVersion"],
    ["flag", "strictMode userActivation"], ["number", "max_ratio"]]));

def kind_name: {array: "list", string: "text", boolean: "flag"}[type] // type;
def misfits($shape; $place): # the values that do not fit, each as a text
  (if $shape == "view" then view_shape elif $shape == "part" then part_shape elif ($shape | type) == "string" then {kind: $shape} else $shape end) as $wanted | . as $value
  | if $value == null or $wanted.kind == "any" then empty
    elif $value | kind_name | IN(($wanted.kind / "|")[]) | not then "\($place | ltrimstr(".")) is \($value | kind_name | if . == "object" then "an object" else "a \(.)" end), not \($wanted.kind / "|" | map(if . == "object" then "an object" else "a \(.)" end) | join(" or "))"
    elif $wanted.needs and ($value | type) == "object" and ($value | has($wanted.needs) | not) then "\($place | ltrimstr(".")) has no \($wanted.needs)"
    elif $wanted.fields and ($value | type) == "object" then $wanted.fields | keys_unsorted[] as $key | .[$key] as $inner | $value[$key] | misfits($inner; "\($place).\($key)")
    elif $wanted.each then $value | keys_unsorted[] as $key | $value[$key] | misfits($wanted.each; "\($place).\($key)")
    else empty end;
def check_shape: # a case as it is, or an error; build_case adds its name
  . as $case | if type != "object" then error("a case is a \(kind_name), not an object") else . end
  | [misfits(case_shape($case.action | strings // ""); "")] | if . == [] then $case else error(join("; ")) end;
