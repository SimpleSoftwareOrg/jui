# A2UI conformance

`conformance/run.sh A2UI_DIR` runs the A2UI v1.0 conformance suites of an a2ui checkout (at the commit of `a2ui.version`) against
`//protocol:protocol` and holds the result to the shrink-only `baseline.txt`; the header of `run.sh` says how, the CI job
`conformance` runs it on every pull request. `tools/gen_cases.py` turns each case into C tables, `tests/runner` runs them and
`tests/model` folds the records into a reference model the runner compares with the case's expectations.

Each case ends in one of four columns: **pass**; **fail (baseline)**, which only `baseline.txt` may hold; **not implemented**,
with the reason `run.sh --verbose --verbose` prints; **other**, a case of another protocol version or one the specification
gives JUI nothing to answer (`not applicable: ...` in its reason).

## JUI's own cases

`conformance/jui/<name>.yaml` holds cases for what JUI adds to A2UI v1.0 ([records.md](../docs/records.md#jui-extensions)), in the
format of the a2ui suites; `tools/gen_cases.py` turns them into suite `jui_<name>` after the a2ui suites, and they count and
are held to the baseline like the others. Two differences: the basic catalog (its `catalogId` at v1.0, or `catalogPaths`
`catalogs/basic/v1/catalog.json`) is the protocol's own table, `protocol_catalog_basic`, with JUI's Basic extensions; and a
`get_renderer_capabilities` case compares each root member its `expect` lists (the a2ui cases list only `"1.0"`), `null` for a
member that must be absent. `jui/basic_extensions.yaml`: the Basic extension properties (TextField `readOnly`, `maxLength`;
Button `juiShortcut`; List `juiSelection`, `juiSelectionMode`) accepted in strict mode with the properties they fold to,
wrong shapes refused with `VALIDATION_FAILED` at the property's path, and the capabilities key `org_simplesoftware_jui_basic`.
A JUI case may also list `catalogPaths` `catalogs/<name>/catalog.json` of this repository: that is the protocol's generated table of
the package, `protocol_catalog_<name>`, with its package layout. `jui/package_catalogs.yaml`: a package enumeration value goes as
its index plus one while a Basic one keeps its name; one connection names all nine known catalogs (Basic and the eight packages);
the 17th distinct catalog of a connection is refused with `VALIDATION_FAILED` (`records_cap_catalog` is 16).

## Evaluation

A case that expects a value (`evaluate_function`, a component property in `validate`) runs the messages through the protocol,
then evaluates the folded program with `core/eval` (`tests/runner/evaluate.c`) over a data model the runner keeps from the same
records, and compares the result; a `Text` property compares as text, the check functions of the cases without a protocol version
compare `valid`. An expected ExpressionError holds when the evaluator fails with the case's message (a case-insensitive substring,
as the reference runners match) or when the protocol refuses the call earlier. When the strict schema check refuses an
`evaluate_function` call the reference runs directly (a string for `numeric`, `""` for `not`), the runner evaluates the call on
its own (`runner_refused_values`). `parse_expression_template` compiles the input as a `formatString` value in non-strict mode
(a parser case names functions no catalog has) and compares the parts of the compiled program with the case's.

## Count

At a2ui `1dec625a` (`a2ui.version`): 678 pass, 0 fail (baseline), 35 not implemented, 169 other, of 882 cases.

## What each suite needs

| suite | needs | owner | today |
|---|---|---|---|
| validator_v1_0, message_processor_v1_0, data_model, data_model_pointers, data_deletion, error_responses, reserved_keys, composition_constraints | message parsing and validation, surface and data state | protocol | pass; 1 other: the list index bound ([below](#count)) |
| add_catalog | `protocol_add_catalogs` | protocol | pass |
| catalog `from_json` | the v1.0 catalog load rules of `tools/catalog/gen.py`, its tables, components checked by the protocol | protocol | pass, but 2: a leaf `$def`'s pattern, minimum and nested object schema (the tables keep a value's kind only), component metadata (the tables keep none) |
| catalog `to_json`, `round_trip`, `validation_schema`, `derive` | an SDK's catalog API: writing a catalog back out, generating a validation schema, pruning a catalog | none | other: JUI compiles catalogs into tables and never writes one out; `derive` is an agent SDK call |
| common_types `validate_common_type` | each definition in its place in a message | protocol | pass; the 2 `Surface` cases other: the Surface container is never on the wire |
| common_types `common_types_schema`, agent_to_renderer `agent_to_renderer_schema` | a schema generated from an SDK's own models | none | other: JUI generates no schema |
| functions `validate`, index_function, expressions `validate` with an expected error | refusal at message validation | protocol | pass; a static `formatString` template's parse error is `VALIDATION_FAILED` with the reference parser's message (lead decision) |
| functions `evaluate_function` with a CatalogError | catalog resolution of a call | protocol | pass |
| functions `evaluate_function` (150) and `validate` with values, expressions `parse_expression_template` (105) and `validate` with values, index_function outside a list | evaluating basic functions and `formatString` templates: the protocol's program, then `core/eval` | protocol, core (`core/eval`) | pass. A call to an `agentOnly` function is a static reference in the message the runner writes, so the protocol refuses it on arrival with `VALIDATION_FAILED`, as the specification requires for static references (a2ui_protocol.md, execution boundary verification: `EXPRESSION_ERROR` is for dynamic references only); the expected ExpressionError holds by the rule [above](#evaluation) |
| index_function in a list (3), multi_catalog `validate` with a `${@index()}` row (1) | the components a collection template makes per list item | core (`core/engine`) | not implemented: the runner's model holds the protocol's records, not the core's expanded rows |
| validation_result | evaluating `@checks` rules: `ValidationResult` objects, severities, order, reactive recovery | core (`core/eval`), runner | 7 pass: the runner evaluates each `@checks` condition with `core/eval` against the surface's data model, coerces it as the specification's CheckRule rules say (`tests/runner/checks.c`) and compares `isValid`, `validationErrors`, `validationResults` and `validationResult` |
| multi_catalog `select_catalog` | which catalog a component or call resolves to (an SDK surface model's `supportedCatalogIds`) | protocol | not implemented: maps onto `@catalogId` in messages once the runner reads a component's resolved catalog |
| message_processor_scaling | time per message as a surface grows | protocol | 2 pass: a `children` array streams into its `children` record, so 800 or 4000 children are not bound by `valueOps`. 1 not implemented: the composition case keeps 4,001 component ids alive at once, 66,902 bytes, past `componentIdBytes` (49,152, [limits.md](../docs/limits.md)). The runner judges such cases by counted work, not wall time (`tests/runner/scaling.c`: bytes fed, feed calls, and record and JSON bytes out, so the result is the same on every machine) |
| rpc_functions | `callRendererFunction` answers and `callAgentFunction` from bindings | protocol, core (`core/eval`) | 35 pass. A call to the harness's `echoArgs`, `agentSecret`, `tagValue` (`"tagged:"` and its value) and `renderTemplate` is evaluated by the runner against the surface's data model (`tests/runner/rpc.c`, `tests/runner/template.c`), other calls with `core/eval`. `renderTemplate` compiles its `value` as a `formatString` template only when it runs, as `parse_expression_template` does: a second, non-strict protocol gets a Basic `Text` whose `text` is `formatString` of the value under the call's `catalogId`, so the nested `${...}` calls resolve in that catalog. A nested call to a `rendererOnly` function answers `INVALID_FUNCTION_CALL` before anything runs, so it wins over an unknown function in the same template. A `uiBindingScenario` runs through the route harness (agent_function_routing); for a check rule the harness turns the routed condition into the rule's ValidationResult with the runner's validation_result code (`runner_failed_check`). A `uiActionFallbackScenario` runs its action's `functionCall` through the route harness as an action; the harness keeps the value an action pipeline returns and judges it (`expectReturns`). The scenario's own local functions are host doubles (`tests/runner/route_double.c`): the catalog declares them as agent functions, and `route_pump` takes their `agent_call` records before they reach the protocol, applies the double's effect (a `setData` as an `updateDataModel` message), and settles the call locally with a `function_result` (null, or the double's error). A step can also judge the data model (`expectData`). 3 other (not applicable): a call timeout (2) and a missing listener (1), with the `TIMEOUT` and `NO_LISTENER` codes of the reference SDKs; A2UI v1.0 has neither code nor a timeout |
| agent_function_routing | routing calls to the agent from bindings, checks and actions: the runner (`tests/runner/route*.c`) evaluates each probe with `jui_eval_route` (`core/eval`), sends the `agent_call` records through the protocol, answers from the case's steps and judges the `callAgentFunction` lines, the errors, the values and the dispatched actions | protocol, core (`core/eval`) | 34 pass. 2 not implemented: schema defaults the tables do not keep; a malformed event context value. 7 other: 5 static calls (a system function, an `agentOnly` call, arguments that fail a declared schema) that the specification refuses at message validation with `VALIDATION_FAILED` (a2ui_protocol.md, execution boundary verification: `EXPRESSION_ERROR` is for dynamic references) while its routing steps report `EXPRESSION_ERROR`; JUI follows the static rule (lead decision), so these cases do not apply; a non-JSON argument (JSON has no NaN); one case for another version |
| accessibility | `@accessibility` in the records ([records.md](../docs/records.md#accessibility-attributes)), folded back into each component's `@accessibility` by the model; the runner compares each attribute of `assertions.accessibilityTree` with it, a binding read from the surface's data model | protocol | 5 pass; 2 not implemented: a label inferred from visible text and the role and state mapping are core/a11y's. The `axeCore` rules need a rendered DOM (render and web lanes): not judged |
| actions | dispatching an action: the runner writes the case's action on a Button in a message (inside a template over the scope's list when the case has a `scope`), evaluates the protocol's own action program with `core/eval` at the scope's data node and item index, as the core does, sends the payload as an `action` record through the protocol and compares the `action` message (`tests/runner/dispatch.c`) | protocol, core (`core/eval`) | 11 pass: a `functionCall` action runs through the route harness as an action pipeline, the harness's `incrementCounter` and `failingAction` as host doubles (the increment written from the case's literal arguments and data model), `openUrl` locally, refused without user activation (a step's `inactive`; `core/eval` refuses `openUrl` when `JuiRoute.activated` is false). 3 other: v0.9 actions (a bare name shorthand, context bound with v0.9 `path`). 4 not implemented: dispatch metadata a host passes (2; a JUI action carries only its display-list digest), an action no v1.0 message can carry (2; JUI refuses it on arrival with `VALIDATION_FAILED`) |
| node_resolution | an SDK `NodeResolver`'s node tree: ids, data paths, resolved props, identity and notifications across updates | protocol, core (`core/engine` walk) | 7 pass: the runner sends the fixture as a v1.0 `createSurface` (`metadata` as `@metadata`), feeds the records to a core engine and reads its frame through the read-only walk (`core/engine/walk.h`): per frame node its component number (mapped to id and type through the protocol's `component` records), parent, data path and resolved properties (a Basic enumeration back to its name; a property the catalog types boolean coerced as `DynamicBoolean`). Identity is the same component row and item at the same place; a retained node emits once per message that changes its resolved properties; envelope metadata comes from the protocol's records; a `write` goes to the bound path as an `updateDataModel`. 1 not implemented: dispatch metadata a host passes. 26 other: their fixtures (`test_data/node/`) load the v0.9.1 basic catalog, so they are cases of another protocol version |
| adapter_conformance | a UI framework adapter's rendered views | protocol, core (`core/engine` walk) | 9 pass: the same walk judges `expectViewTree` (ids, types, resolved properties), `expectDataModel`, an empty `expectOutbound`, view identity, and a `user_input` written through the target's `value` binding. 13 not implemented: gestures on a Button (4); the errors, accessibility tree, theme and subscriptions of a rendered view, an unmount and a removed view (6); no placeholder node for a pending child (1), a node's validation state (1), a tab selected by input (1). A list or object a `formatString` template interpolates is written as JSON (a2ui_protocol.md, type conversion; `jui_expr_stringify`) |
| url_security_policy | a URL policy for media, navigation and embeds | none yet | other: a proposal (`specification/proposals/url_security_policy.md`), not part of v1.0; no upstream core harness runs it (#4045) |
| data_context | v0.9 | none | other |
| jui_basic_extensions | JUI's Basic extension properties and their capabilities key ([above](#juis-own-cases)) | protocol | pass |
| jui_package_catalogs | package enumeration values as numbers, the nine known catalogs and the catalog cap in one connection ([above](#juis-own-cases)) | protocol | pass |

The baseline is empty. `data_model/test_data_model_rejects_excessive_list_index` is counted as other (not applicable): it
writes index 10,000 of a list, the reference SDKs' own bound, which no specification text sets; JUI declares its bound as
`listIndex` and refuses past it with `DATA_ERROR` ([limits.md](../docs/limits.md#how-the-caps-meet)). Accepting index 10,000 would
pad 9,997 null nodes into a node pool of 4,096, about 160 KB more owned RAM than the 1 MiB budget leaves.
