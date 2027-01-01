# conformance/tools/emit.jq: the records of the cases (cases.jq) as C: a ConformanceCase each (conformance/tests/runner/runner.h). What a case points to stands
# in its place as a compound literal; only the catalogs have names, for many cases share one.
include "gen";
include "cases";
include "nodes";
include "calls";
include "shape";

def built($set): # of {suite, case}
  (.case | check_shape) as $case | $case.action as $action | {suite, name: $case.name, action: $action, status: "run", reason: null} as $record
  | ($case | case_version | if truthy then . elif $action == "resolve_nodes" and ($case.fixture | truthy) then $set.fixtures[$case.fixture].catalog // "" | path_version else null end) as $version
  | {case: $case, record: $record}
  | if $version != null and $version != "1.0" and $action != "data_model" then $record | skip("protocol version \($version)")
    elif $action | IN("url_policy_check", "url_policy_resolution", "url_policy_entries", "url_policy_catalog", "url_redact") then
      $record | skip("not applicable: the URL security policy is a proposal (specification/proposals/url_security_policy.md), not part of A2UI v1.0; the suite's own README says no core harness runs it yet (#4045)")
    elif $action == "agent_to_renderer_schema" then
      $record | skip("not applicable: the case compares the schema an SDK generates from its own message models with the published one; JUI generates no schema, it parses the wire format directly")
    elif $action == "common_types_schema" then
      $record | skip("not applicable: the case compares the schema an SDK generates from its own models with common_types.json; JUI generates no schema (validate_common_type checks the same rules on JUI's own parser)")
    elif $action | IN("process_messages", "validate") then build_messages($set)
    elif $action == "data_model" then build_data
    elif $action == "evaluate_function" then build_evaluate($set)
    elif $action == "dispatch_action" then build_dispatch($set)
    elif $action == "select_catalog" then build_select
    elif $action == "resolve_nodes" then build_nodes($set)
    elif $action == "render_surface" then build_view($set)
    elif $action == "route_agent_function" then build_route($set)
    elif $action == "parse_expression_template" then build_template($set)
    elif $action == "accessibility_check" then build_accessibility($set)
    elif $action == "get_renderer_capabilities" then build_capabilities($set)
    elif $action == "get_renderer_data_model" then build_renderer_data_model($set)
    elif $action == "handle_rpc" then build_rpc($set)
    elif $action == "measure_growth" then build_scaling($set)
    elif $action | IN("from_json", "to_json", "round_trip", "validation_schema", "derive") then build_catalog($set)
    elif $action == "validate_common_type" then build_common_type($set)
    else $record | notimpl("action \($action // "None")") end;

def build_case($set): .case as $case | try built($set) catch error("the case \($case | objects | .name): \(if type == "object" then tojson else . end)");

# --- C

def c_bool: if truthy then "true" else "false" end;
def c_maybe: if . == null then "-1" elif truthy then "1" else "0" end;
def c_text: # a literal holds up to 4095 bytes
  if . == null then "NULL" elif utf8bytelength < 4000 then c_string
  else "(const char[]){" + ([explode[] | if . < 128 then "'\\\(octal)'" else [.] | implode | c_string | .[1:-1] | scan("\\\\[0-7]{3}") | "'\(.)'" end] | join(", ")) + ", 0}" end;
def c_row: "{" + join(", ") + "}";
def c_list($type): if . == null or . == [] then "NULL" else "(const \($type)[])" + c_row end; # of texts of C
def c_one($type): if . == null then "NULL" else "&(const \($type))" + c_row end;
def c_texts: "(const char *const[])" + (map(c_text) + ["NULL"] | c_row);
def size: if . == null then "-1" else length | tostring end;

def c_error: if . != null then [.category, .code, .surface_id, .path, .function_call_id, .message | c_text] else . end | c_one("ConformanceError");
def c_components:
  if . == null then ["NULL", "-1"] else
    [.[] | objects | [(.id | if . == null then "None" else tostring end | c_text), (del(.id, ."@metadata") | tojson | c_text)] | c_row] | [c_list("ConformanceComponent"), size] end | join(", ");
def c_surface:
  def json_text: if . == null then "NULL" else tojson | c_text end;
  [(.id | c_text), (.exists | c_maybe), (.send_data_model | c_maybe), (.components | c_components), (.data_model | json_text), (.metadata | json_text), (.accessibility | c_bool), (.subset | c_bool),
   (.checks | json_text)] | c_row;
def c_value: [(.surface, .component, .property | c_text), "value_\(.mode)", (.expect | c_text), (.error | c_error), (.call | c_text)] | c_row;
def c_catalogs: [.[]? | if .builtin then "&\(.builtin)" else "&\(.name)" end] | c_list("ProtocolCatalog *const");
def c_step:
  [(.messages | c_texts), (.messages | size), (.error | c_error), (.surfaces | map(c_surface) | c_list("ConformanceSurface")), (.surfaces | size), (.allowed | tostring),
   (.catalogs // [] | c_catalogs, size), (.values | map(c_value) | c_list("ConformanceValue")), (.values | size)] | c_row;
def c_data_step:
  def maybe_texts: if . == null then "NULL" else c_texts end;
  [data_ops[.op], (.path, .message, .expect | c_text), (.expect_absent | c_bool), data_types[.expect_type], (.error | c_error), (.notified | maybe_texts, size),
   (.values | if . == null then ["NULL", "NULL", "-1"] else [(keys_unsorted | c_texts), ([.[] | tojson] | c_texts), size] end)[]] | c_row;
def c_ops: [(.[]? | ["records_op_\(.[0])", (.[1] | c_text), (.[2] | c_double), (.[3] | tostring)] | c_row)] | c_list("ConformanceOp");
def c_rpc:
  if . != null then
    [(.message | c_text), ([(.mock | c_ops), (.mock // [] | size), "NULL"] | c_row), (.mock_error, .response, .call_id | c_text), ([(.call | c_ops), (.call // [] | size), (.function | c_text)] | c_row),
     (.outbound | c_text), (.second | c_bool), (.after // "rpc_after_none"), (.cancel, .inbound, .result | c_text), (.late, .evaluate | c_bool)] else . end | c_one("ConformanceRpc");
def c_route:
  if . != null then
    [([.steps[] | [.kind, .as, (.message | c_text), (.count | tostring), (.keys | if . == [] then "NULL" else c_texts end), (.has_message | c_bool), (.name | c_text), (.call | tostring), (.answer, .outbound | c_text),
        (.any_order | c_bool), (.errors, .values, .actions, .rule, .returns, .data | c_text), (.inactive | c_bool)] | c_row] | c_list("ConformanceRouteStep")), (.steps | size), (.listener | c_bool),
     (.setup | c_texts, size), (.locals | c_texts, size), (.doubles | (map([.name, .effect, .code, .message | c_text] | c_row) | c_list("ConformanceRouteDouble")), size)] else . end | c_one("ConformanceRoute");
def c_scaling:
  if . != null then
    [(.pieces | (map([(.[0] | c_text), (.[1] | c_bool), (.[2] | c_text)] | c_row) | c_list("ConformancePiece")), size), (.sizes | map(tostring) | c_row), (.max_ratio | c_double), (.allowed | tostring)]
  else . end | c_one("ConformanceScaling");
def c_check:
  if . != null then
    [(.refusal | c_text), (.refused | c_bool), (.message, .catalog_id, .version | c_text), (.components | (if . == null then "NULL" else c_texts end), size),
     (.functions | (if . == null then . else map([(.[0] | c_text), (.[1:][] | tostring)] | c_row) end | c_list("ConformanceFunction")), size), (.builtin | c_bool), (.contained | tostring),
     (.metadata | (if . == [] then "NULL" else map(.[0]) | c_texts end), (map(.[1] | c_text) | c_list("char *const")), size)] else . end | c_one("ConformanceCatalogCheck");

def c_case: # of a record whose catalogs have names
  (.status == "run") as $run | ($run and .action == "data_model") as $data | ($run and ($data | not) and (.action | IN("get_renderer_capabilities", "scaling", "route") | not)) as $stepped
  | [(.suite, .name | c_text),
     ({data_model: "action_data", get_renderer_capabilities: "action_capabilities", get_renderer_data_model: "action_renderer_data_model", rpc: "action_rpc", scaling: "action_scaling", catalog: "action_catalog",
       route: "action_route", dispatch: "action_dispatch", nodes: "action_nodes"}[.action // ""] // "action_messages"),
     {run: "case_run", skip: "case_skipped", notimpl: "case_not_implemented"}[.status], (.reason | c_text), (.strict | c_bool),
     (if $run and ($data | not) then .catalogs else [] end | c_catalogs, size), (if $stepped then .steps | map(c_step) | c_list("ConformanceStep") else "NULL" end),
     (if $data then .steps | map(c_data_step) | c_list("ConformanceDataStep") else "NULL" end), (if $data or $stepped then .steps else [] end | size),
     (if $data then (.initial | c_text), (.watch | c_texts, size) else "NULL", "NULL", "0" end), (.expected, .version | c_text),
     (if $run then (.rpc | c_rpc), (.scaling | c_scaling), (.catalog | c_check), (.route | c_route) else "NULL", "NULL", "NULL", "NULL" end)] | c_row;

def named_catalogs: # of records: {lines, records}: each catalog once, the records hold its name
  def name_them: # of {state, list}
    reduce .list[] as $catalog (.state + {done: []};
      if $catalog.builtin then .done += [$catalog] else
        ($catalog | del(.inline) | tojson) as $key
        | (if .names[$key] then . else
             "catalog_\(.names | length + 1)" as $name | .names[$key] = $name
             | .lines += ($catalog | .id as $id | .version as $version | .hash as $hash | .definition as $definition
                 | (.document | catalog_tables($id; $version; $hash // "0000000000000000"; null)) | emit($name; "static "; "static "; $definition | c_text; {}) | .lines + .catalog) end)
        | .done += [{name: .names[$key]}] end);
  reduce .[] as $record ({names: {}, lines: [], records: []};
    if $record.status != "run" or $record.action == "data_model" then .records += [$record] else
      .records as $records | ({state: del(.records), list: $record.catalogs} | name_them) as $one
      | (reduce (if $record.action | IN("get_renderer_capabilities", "scaling", "route") then empty else $record.steps | to_entries[] | select(.value.catalogs != null) end) as $step ({state: ($one | del(.done)), record: ($record | .catalogs = $one.done)};
          ({state, list: $step.value.catalogs} | name_them) as $more | .record.steps[$step.key].catalogs = $more.done | .state = ($more | del(.done)))) as $all
      | $all.state + {records: ($records + [$all.record])} end);

def c_file: # of records
  named_catalogs
  | (["#include <stddef.h>", "", "#include \"conformance/tests/runner/runner.h\"", "#include \"rt/platform.h\"", ""] + .lines + ["static const ConformanceCase conformance_cases[] = {"])[],
    (.records[] | "    \(c_case),"), "};", "", "int main(int argc, char **argv) {", "    return runner_main(argc, argv, conformance_cases, \(.records | length));", "}";
