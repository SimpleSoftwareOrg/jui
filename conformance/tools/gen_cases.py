"""conformance/tools/gen_cases.py A2UI_DIR OUT: the A2UI conformance suites of an a2ui checkout as C tables.

Reads conformance/core/<suite>.yaml and the basic catalog of the checkout at A2UI_DIR and writes OUT (conformance/generated/cases.c,
git-ignored): one ConformanceCase per case (conformance/tests/runner/runner.h) and the ProtocolCatalog tables each case opens the
protocol with. YAML is read here only, never at run time; nothing of the checkout is committed.
Then JUI's own suites, conformance/jui/<name>.yaml, as suite jui_<name>: the same case format, but the basic catalog (its catalogId,
v1.0, or catalogPaths catalogs/basic/v1/catalog.json) is the protocol's own table, &protocol_catalog_basic, with JUI's Basic
extensions (tools/catalog/basic_extensions.json), and catalogPaths catalogs/<name>/catalog.json of this repository is the protocol's
generated table of that JUI package, &protocol_catalog_<name>, with its package layout. A get_renderer_capabilities case expects each
root member it lists, null for a member that must be absent. Last, conformance/stored/<name>.json as suite jui_stored: screens as an
application keeps them, each a list of components.
"""

import copy
import importlib.util
import json
import re
import pathlib
import posixpath
import sys

import yaml

sys.dont_write_bytecode = True
GENERATOR = pathlib.Path(__file__).resolve().parents[2] / "tools" / "catalog" / "gen.py"
JUI_SUITES = pathlib.Path(__file__).resolve().parents[1] / "jui"
REPOSITORY = pathlib.Path(__file__).resolve().parents[2]
STORED = pathlib.Path(__file__).resolve().parents[1] / "stored"
JUI_PREFIX = "jui_"
BUILTIN_BASIC = "protocol_catalog_basic"
spec = importlib.util.spec_from_file_location("catalog_gen", GENERATOR)
catalog_gen = importlib.util.module_from_spec(spec)
spec.loader.exec_module(catalog_gen)

SUITES = [
    "validator_v1_0",
    "message_processor_v1_0",
    "data_model",
    "data_model_pointers",
    "data_deletion",
    "error_responses",
    "reserved_keys",
    "composition_constraints",
    "add_catalog",
    "multi_catalog",
    "index_function",
    "validation_result",
    "expressions",
    "functions",
    "data_context",
    "actions",
    "accessibility",
    "adapter_conformance",
    "agent_function_routing",
    "agent_to_renderer",
    "catalog",
    "common_types",
    "message_processor_scaling",
    "node_resolution",
    "rpc_functions",
    "url_security_policy",
]

SUPPORTED_ACTIONS = {"route_agent_function", "validate", "parse_expression_template", "process_messages", "data_model", "get_renderer_capabilities", "get_renderer_data_model", "handle_rpc",
                     "measure_growth", "validate_common_type", "from_json", "to_json", "round_trip", "validation_schema", "derive",
                     "evaluate_function", "accessibility_check", "dispatch_action", "resolve_nodes",
                     "render_surface", "select_catalog"}
CHECK_EXPECT_KEYS = ("isValid", "validationErrors", "validationResults", "validationResult")
SURFACE_EXPECT_KEYS = {"exists", "components", "dataModel", "sendDataModel", "metadata", *CHECK_EXPECT_KEYS}
ALLOWANCES = {"allowOrphanComponents": 1, "allowDanglingReferences": 2, "allowMissingRoot": 4}
PROTOCOL_ALLOW_CYCLES = 8
BASIC_PATH = "catalogs/basic/v1/catalog.json"
BASIC_ALIASES = ["basic", "standard", "v1.0:basic"]
DATA_OPS = {"get": "data_op_get", "set": "data_op_set", "delete": "data_op_delete", "dispose": "data_op_dispose",
            "mutate_input": "data_op_mutate_input"}
EXPECT_TYPES = {None: "data_type_any", "list": "data_type_list", "object": "data_type_object", "map": "data_type_object"}
DATA_SURFACE = "data-model"
RPC_VALUES = {"playMedia": {"playing": True, "timestamp": 0}, "openExternalUrl": {"opened": True}, "syncState": None,
              "agentSecret": "AGENT_OK", "secretRendererOnly": "SECRET"}
RPC_FAILURES = {"failingFunction": "An error occurred during function execution."}
RPC_DOUBLES = {"echoArgs", "agentSecret", "renderTemplate", "tagValue"}
RPC_NOT_APPLICABLE = {
    "timeoutMs": "not applicable: A2UI v1.0 sets no timeout for callAgentFunction and has no TIMEOUT error code; the protocol keeps a "
                 "call pending until an answer, a deleteSurface or a close",
    "outboundListener": "not applicable: A2UI v1.0 has no NO_LISTENER error code, and a missing listener is a transport condition: "
                        "the protocol always writes callAgentFunction to its JSON outbox",
}
NOT_IMPLEMENTED_ACTIONS = {
}
URL_POLICY = ("the URL security policy is a proposal (specification/proposals/url_security_policy.md), not part of A2UI v1.0; "
              "the suite's own README says no core harness runs it yet (#4045)")
NOT_APPLICABLE_ACTIONS = {
    "url_policy_check": URL_POLICY,
    "url_policy_resolution": URL_POLICY,
    "url_policy_entries": URL_POLICY,
    "url_policy_catalog": URL_POLICY,
    "url_redact": URL_POLICY,
    "agent_to_renderer_schema": "the case compares the schema an SDK generates from its own message models with the published one; "
                                "JUI generates no schema, it parses the wire format directly",
    "common_types_schema": "the case compares the schema an SDK generates from its own models with common_types.json; JUI generates "
                           "no schema (validate_common_type checks the same rules on JUI's own parser)",
}
OPS = {"null": "records_op_null", "true": "records_op_true", "false": "records_op_false", "number": "records_op_number",
       "string": "records_op_string", "list": "records_op_list", "object": "records_op_object"}
LITERAL_CAP = 4000
VALUE_OPS_CAP = 1024
ID_ARENA_BYTES = 73728
ID_BLOCK_HEADER = 8
PROBE_CATALOG = "probe"
UNIONS = ("anyComponent", "anyFunction")
ACCESSIBILITY_ATTRIBUTES = {"label", "description", "live", "hidden"}


def to_json(value):
    return json.dumps(value, ensure_ascii=False, separators=(",", ":"), default=str)


def c_string(text):
    if text is None:
        return "NULL"
    out = ['"']
    for byte in text.encode("utf-8"):
        char = chr(byte)
        if char == '"' or char == "\\":
            out.append("\\" + char)
        elif 0x20 <= byte < 0x7F and char != "?":
            out.append(char)
        else:
            out.append("\\%03o" % byte)
    out.append('"')
    return "".join(out)


def normalize_version(version):
    if version is None:
        return None
    text = str(version)
    return text[1:] if text.startswith("v") else text


def case_version(case):
    version = case.get("protocolVersion")
    if version is None and isinstance(case.get("catalog"), dict):
        version = case["catalog"].get("protocolVersion")
    return normalize_version(version)


def fixture_version(case, catalogs):
    if case.get("action") != "resolve_nodes" or not case.get("fixture"):
        return None
    fixture = yaml.safe_load((catalogs.a2ui_dir / "conformance" / case["fixture"]).read_text()) or {}
    return path_version(fixture.get("catalog") or "")


def path_version(path):
    for marker, version in (("v0_8", "0.8"), ("v08", "0.8"), ("v0_9_1", "0.9.1"), ("v0_9", "0.9"), ("v09", "0.9")):
        if marker in path:
            return version
    return None


class CatalogSet:
    def __init__(self, a2ui_dir, own_basic=False):
        self.a2ui_dir = a2ui_dir
        self.basic_document = json.loads((a2ui_dir / BASIC_PATH).read_text())
        self.basic_id = self.basic_document["catalogId"]
        self.own_basic = own_basic

    def basic(self, catalog_id, version="1.0"):
        if self.own_basic and catalog_id == self.basic_id and version == "1.0":
            return {"id": catalog_id, "version": version, "document": None, "builtin": BUILTIN_BASIC}
        return {"id": catalog_id, "version": version, "document": self.basic_document}

    def package(self, path):
        parts = pathlib.PurePosixPath(path).parts
        if not self.own_basic or len(parts) != 3 or parts[0] != "catalogs" or parts[2] != "catalog.json":
            return None
        source = REPOSITORY / path
        if not source.is_file():
            return None
        document = json.loads(source.read_text())
        version = normalize_version(document.get("protocolVersion")) or "1.0"
        return {"id": document["catalogId"], "version": version, "document": None, "builtin": f"protocol_catalog_{parts[1]}"}

    def from_path(self, path, version):
        if self.own_basic and path == BASIC_PATH:
            return [self.basic(self.basic_id)]
        package = self.package(path)
        if package:
            return [package]
        data = (self.a2ui_dir / path).read_bytes()
        document = json.loads(data)
        catalog_id = document.get("catalogId") or document.get("id") or "test-catalog"
        own_version = normalize_version(document.get("protocolVersion")) or path_version(path) or version
        found = [{"id": catalog_id, "version": own_version, "document": document, "hash": catalog_gen.catalog_hash(data)}]
        if catalog_id != "test-catalog":
            found.append({"id": "test-catalog", "version": own_version, "document": document, "hash": catalog_gen.catalog_hash(data)})
        return found

    def inline(self, spec, catalog_id, version):
        own_version = normalize_version(spec.get("protocolVersion")) or version
        return {"id": catalog_id, "version": own_version, "document": spec}

    def added_later(self, case):
        version = case_version(case) or "1.0"
        return [self.from_path(path, version)[0] for step in case.get("steps") or [] for path in step.get("addCatalogPaths") or []]

    def for_case(self, case):
        version = case_version(case) or "1.0"
        later = {catalog["id"] for catalog in self.added_later(case)}
        registry = {self.basic_id: self.basic(self.basic_id)}
        explicit = set()
        for alias in BASIC_ALIASES:
            registry[alias] = self.basic(alias, "0.9" if alias == "standard" else "1.0")
        single = case.get("catalog")
        if isinstance(single, dict) and isinstance(single.get("catalogSchema"), dict):
            single = {**single["catalogSchema"], "protocolVersion": single.get("protocolVersion")}
        if isinstance(single, dict) and ("components" in single or "catalogId" in single):
            catalog_id = single.get("catalogId") or f"catalog-{case.get('name')}"
            registry[catalog_id] = dict(self.inline(single, catalog_id, version), inline=True)
            explicit.add(catalog_id)
        for item in case.get("catalogs") or []:
            if isinstance(item, dict):
                schema = item.get("catalogSchema", item)
                catalog_id = schema.get("catalogId") or item.get("catalogId")
                if catalog_id:
                    own = self.inline(schema, catalog_id, normalize_version(item.get("protocolVersion")) or version)
                    registry[catalog_id] = dict(own, inline=True)
                    explicit.add(catalog_id)
        for path in case.get("catalogPaths") or []:
            for catalog in self.from_path(path, version):
                registry[catalog["id"]] = catalog
                explicit.add(catalog["id"])
        expects_catalog_error = isinstance(case.get("expectError"), dict) and case["expectError"].get("category") in (
            "CatalogError",
            "A2uiCatalogError",
        )
        if not expects_catalog_error:
            for message in all_messages(case):
                body = message.get("createSurface") if isinstance(message, dict) else None
                named = body.get("catalogId") if isinstance(body, dict) else None
                if isinstance(named, str) and named not in registry and named not in later:
                    message_version = normalize_version(message.get("version")) or version
                    registry[body["catalogId"]] = self.basic(body["catalogId"], message_version)
        texts = [to_json(message) for message in all_messages(case)]
        named = [catalog for catalog in registry.values() if catalog["id"] in explicit]
        mentioned = [catalog for catalog in registry.values() if any(to_json(catalog["id"]) in text for text in texts)]
        return named + [catalog for catalog in mentioned if catalog not in named]


def unbatched(raw):
    if isinstance(raw, dict) and isinstance(raw.get("messages"), list):
        return unbatched(raw["messages"])
    if isinstance(raw, list):
        return [message for item in raw for message in unbatched(item)]
    return [raw]


def all_messages(case):
    messages = unbatched(case.get("messages") or case.get("payload") or [])
    for step in case.get("steps") or []:
        messages.extend(unbatched(step.get("messages") or step.get("payload") or ([step["message"]] if "message" in step else [])))
    return messages


def expected_error(error):
    if not error:
        return None
    if not isinstance(error, dict):
        return {"category": None, "code": None, "surface_id": None, "path": None, "function_call_id": None}
    renderer = error.get("rendererError") or {}
    wire = renderer.get("error") if isinstance(renderer, dict) else None
    wire = wire if isinstance(wire, dict) else {}
    return {
        "category": error.get("category"),
        "code": wire.get("code") or error.get("code"),
        "surface_id": wire.get("surfaceId", error.get("surfaceId")),
        "path": wire.get("path", error.get("path")),
        "function_call_id": wire.get("functionCallId", error.get("functionCallId")),
    }


def expected_surfaces(expect):
    if not expect:
        return [], None
    unsupported = [key for key in expect if key != "surfaces"]
    if unsupported:
        return [], f"expect key {unsupported[0]}"
    surfaces = []
    for surface_id, state in (expect.get("surfaces") or {}).items():
        extra = [key for key in state if key not in SURFACE_EXPECT_KEYS]
        if extra:
            return [], f"surface expect key {extra[0]}"
        components = state.get("components")
        subset = isinstance(components, dict)
        if isinstance(components, dict):
            components = [dict(value, id=key) for key, value in components.items()]
        surfaces.append(
            {
                "id": surface_id,
                "exists": state.get("exists"),
                "send_data_model": state.get("sendDataModel"),
                "components": components,
                "data_model": state.get("dataModel"),
                "metadata": state.get("metadata"),
                "subset": subset,
                "checks": {key: state[key] for key in CHECK_EXPECT_KEYS if key in state} or None,
            }
        )
    return surfaces, None


def message_steps(case):
    action = case["action"]
    if action == "process_messages" and ("messages" in case or "payload" in case):
        raw = case.get("messages") or [case["payload"]]
        return [{"messages": raw, "expectError": case.get("expectError"), "expect": case.get("expect")}]
    if "steps" not in case:
        return [case]
    steps = []
    for index, step in enumerate(case["steps"]):
        last = index == len(case["steps"]) - 1
        merged = dict(step)
        if last and not (step.get("expectError") or step.get("expect_error")):
            merged["expectError"] = case.get("expectError") or case.get("expect_error")
        if last and not step.get("expect"):
            merged["expect"] = case.get("expect")
        steps.append(merged)
    return steps


def step_allowed(step):
    config = step.get("validationConfig")
    if not isinstance(config, dict):
        return -1
    return sum(bit for key, bit in ALLOWANCES.items() if config.get(key))



def sent_component_ids(case):
    found = set()
    for message in all_messages(case):
        body = (message.get("createSurface") or message.get("updateComponents")) if isinstance(message, dict) else None
        for component in (body or {}).get("components") or []:
            if isinstance(component, dict):
                found.add(component.get("id"))
    return found


def template_row(case):
    sent = sent_component_ids(case)
    for step in message_steps(case):
        for state in ((step.get("expect") or {}).get("surfaces") or {}).values():
            components = state.get("components") if isinstance(state, dict) else None
            names = components.keys() if isinstance(components, dict) else [c.get("id") for c in components or [] if isinstance(c, dict)]
            for name in names:
                if name not in sent and re.fullmatch(r".+_[0-9]+", str(name)):
                    return name
    return None


def scope_errors(raw, error):
    message = error.get("message") if isinstance(error, dict) else None
    if not message or "@index" not in message:
        return []
    values = []
    for item in raw:
        body = (item.get("createSurface") or item.get("updateComponents")) if isinstance(item, dict) else None
        for component in (body or {}).get("components") or []:
            for key, value in component.items():
                if isinstance(value, dict) and value.get("@call") == "@index":
                    values.append({"surface": body.get("surfaceId"), "component": component.get("id"), "property": key, "mode": "exact",
                                   "expect": "null", "error": {"category": "ExpressionError", "code": None, "surface_id": None,
                                                               "path": None, "function_call_id": None, "message": message}})
    return values


def build_message_case(case, catalogs=None, held=None):
    steps = []
    for step in message_steps(case):
        added = None
        if "addCatalogPaths" in step:
            version = case_version(case) or "1.0"
            held = held + [catalogs.from_path(path, version)[0] for path in step["addCatalogPaths"]]
            added = list(held)
        raw = step.get("messages") or step.get("payload") or ([step["message"]] if "message" in step else [])
        raw = raw if isinstance(raw, list) else [raw]
        error = expected_error(step.get("expectError") or step.get("expect_error"))
        surfaces, reason = expected_surfaces(step.get("expect"))
        if reason:
            return None, reason
        steps.append({"messages": [to_json(message) for message in raw], "error": error, "surfaces": surfaces, "allowed": step_allowed(step),
                      "catalogs": added, "values": scope_errors(raw, step.get("expectError") or step.get("expect_error"))})
    return steps, None


def data_message(path, value):
    body = {"surfaceId": DATA_SURFACE, "path": path if path is not None else "/", "value": value}
    return to_json({"version": "1.0", "updateDataModel": body})


def initial_message(initial):
    body = {"surfaceId": DATA_SURFACE, "catalogId": DATA_SURFACE}
    if initial is not None:
        body["dataModel"] = initial
    return to_json({"version": "1.0", "createSurface": body})


DATA_NOT_APPLICABLE = {
    "test_data_model_rejects_excessive_list_index":
        "not applicable: 10,000 is the reference SDKs' own list index bound, not specification text (A2UI v1.0 states no bound); "
        "JUI declares listIndex (docs/limits.md) and refuses past it with DATA_ERROR, the refusal the case's other steps expect",
}


def build_data_case(case):
    steps = []
    for step in case.get("steps", []):
        op = step.get("op")
        if op not in DATA_OPS:
            return None, f"data op {op}"
        if step.get("expect_type") not in EXPECT_TYPES:
            return None, f"data type {step.get('expect_type')}"
        error = step.get("expect_error")
        steps.append(
            {
                "op": op,
                "path": step.get("path"),
                "message": data_message(step.get("path"), step.get("value")) if op in ("set", "delete") else None,
                "expect": to_json(step["expect"]) if "expect" in step else None,
                "expect_absent": bool(step.get("expect_absent")),
                "expect_type": step.get("expect_type"),
                "error": expected_error(error) if error else None,
                "notified": step.get("expect_notified"),
                "values": step.get("expect_values"),
            }
        )
    return steps, None


def strict_for(case):
    if "strictMode" in case:
        return bool(case["strictMode"])
    allowances = ("allowOrphanComponents", "allowDanglingReferences", "allowMissingRoot")
    config = case.get("validationConfig")
    if isinstance(config, dict) and not any(config.get(key) for key in allowances):
        return True
    return case["action"] == "validate"


def build_capabilities_case(case, record, catalogs):
    args = case.get("args") or {}
    expect = case.get("expect") or {}
    if normalize_version(args.get("version", "1.0")) != "1.0" or "1.0" not in expect:
        record.update(status="skip", reason=f"protocol version {args.get('version')}")
        return record
    found = catalogs.for_case(case)
    if args.get("includeInlineCatalogs"):
        found = [dict(catalog, definition=to_json(catalog["document"])) if catalog.get("inline") else catalog for catalog in found]
    record.update(catalogs=found, expected=to_json(expect), steps=[], strict=False)
    return record


def build_data_model_case(case, record, catalogs):
    args = case.get("args") or {}
    versions = {normalize_version(message.get("version")) for message in all_messages(case) if isinstance(message, dict)}
    if versions - {"1.0"}:
        record.update(status="skip", reason=f"a message of protocol version {sorted(versions - {'1.0'})[0]}")
        return record
    steps, reason = build_message_case({key: value for key, value in case.items() if key != "expect"})
    if reason:
        record.update(status="notimpl", reason=reason)
        return record
    record.update(catalogs=catalogs.for_case(case), steps=steps, strict=strict_for(case), expected=to_json(case.get("expect")),
                  version=normalize_version(args.get("version", "1.0")))
    return record


def value_ops(value, ops):
    if value is None or isinstance(value, bool):
        ops.append((OPS["null" if value is None else ("true" if value else "false")], None, 0, 0))
    elif isinstance(value, (int, float)):
        ops.append((OPS["number"], None, value, 0))
    elif isinstance(value, str):
        ops.append((OPS["string"], value, 0, 0))
    elif isinstance(value, list):
        for item in value:
            value_ops(item, ops)
        ops.append((OPS["list"], None, 0, len(value)))
    else:
        for key, item in value.items():
            ops.append((OPS["string"], key, 0, 0))
            value_ops(item, ops)
        ops.append((OPS["object"], None, 0, len(value)))
    return ops


def computed(value):
    text = to_json(value)
    return "@path" in text or "@call" in text or "${" in text


def called_names(value):
    names, stack = set(), [value]
    while stack:
        item = stack.pop()
        if isinstance(item, dict):
            names |= {item["@call"]} if isinstance(item.get("@call"), str) else set()
            stack.extend(item.values())
        elif isinstance(item, list):
            stack.extend(item)
        elif isinstance(item, str) and "${" in item:
            names.add("${")
    return names


def rpc_primary(case, message, outbound):
    args = case["args"]
    call = ((message or {}).get("callRendererFunction") or {}).get("callFunction") or {}
    response = ((case.get("expect") or {}).get("response") or {}).get("rendererFunctionResponse") or {}
    named = call.get("catalogId") if "Catalog not found" not in ((response.get("error") or {}).get("message") or "") else None
    version = normalize_version(args.get("catalogVersion") or (case.get("catalog") or {}).get("protocolVersion")) or "1.0"
    return args.get("catalogId") or named or ((outbound or {}).get("callFunction") or {}).get("catalogId") or "basic", version


def rpc_catalogs(case, catalogs, primary, version, components):
    groups = {primary: {}}
    for name, meta in (case["args"].get("functionMetadata") or {}).items():
        schema = meta.get("schema") or meta.get("parameters") or {"type": "object"}
        entry = {"allowedCallers": meta.get("allowedCallers", "rendererOrAgent"), "properties": {"args": schema}}
        groups.setdefault(meta.get("catalogId") or primary, {})[name] = entry
    groups.setdefault("basic", {})
    found = []
    for catalog_id, functions in groups.items():
        basic = catalogs.basic_document.get("functions") or {} if catalog_id == "basic" else {}
        unions = {key: value for key, value in (catalogs.basic_document.get("$defs") or {}).items() if key not in UNIONS}
        document = {**catalogs.basic_document, "catalogId": catalog_id, "components": [], "functions": {**basic, **functions},
                    "$defs": unions}
        if catalog_id == "basic" and components:
            document = {**catalogs.basic_document, "catalogId": catalog_id, "functions": {**basic, **functions}}
        found.append({"id": catalog_id, "version": version, "document": document})
    return found


def rpc_setup(case, primary, outbound):
    args = case["args"]
    surface = args.get("surfaceId") or (outbound or {}).get("surfaceId")
    if not isinstance(surface, str):
        return []
    body = {"surfaceId": surface, "catalogId": primary}
    if isinstance(args.get("dataModel"), dict):
        body["dataModel"] = args["dataModel"]
    return [to_json({"version": "1.0", "createSurface": body})]


def rpc_inbound(case, message):
    expect = case.get("expect") or {}
    response = expect.get("response")
    body = (response or {}).get("rendererFunctionResponse") or {}
    call = (message.get("callRendererFunction") or {}).get("callFunction") or {}
    name = call.get("@call")
    names = called_names(call)
    templated = "renderTemplate" in names
    if case.get("expectError") or "error" in expect:
        return {"error": expected_error(case.get("expectError") or expect["error"])}, None
    if "error" in body and name not in RPC_FAILURES and not templated:
        return {"error": {"category": None, "code": body["error"].get("code"), "surface_id": None, "path": None,
                          "function_call_id": body.get("functionCallId")}}, None
    if response is None:
        return {"error": None}, None
    evaluate = (names - {"${"} if templated else names) <= RPC_DOUBLES
    if not evaluate and (computed(call.get("args")) or name not in RPC_VALUES and name not in RPC_FAILURES):
        return None, "the answer needs function evaluation of the call's arguments (core lane)"
    return {"rpc": {"message": to_json(message), "mock": value_ops(RPC_VALUES.get(name), []) if name in RPC_VALUES else [],
                    "mock_error": RPC_FAILURES.get(name), "response": to_json(response), "evaluate": evaluate}}, None


def rpc_outbound(case, outbound, primary):
    args = case["args"]
    call = outbound.get("callFunction") or {}
    expected = {"surfaceId": outbound["surfaceId"], "functionCallId": outbound["functionCallId"],
                "callFunction": {"@call": call.get("@call"), "catalogId": primary, "args": call.get("args") or {}}}
    after = args.get("afterCall")
    late = args.get("lateInboundResponse")
    return {"rpc": {"call_id": outbound["functionCallId"], "call": value_ops(call.get("args") or {}, []), "function": call.get("@call"),
                    "outbound": to_json({"version": "1.0", "callAgentFunction": expected}), "second": "secondOutboundCall" in args,
                    "after": {None: "rpc_after_none", "cancel": "rpc_after_cancel", "dispose": "rpc_after_dispose"}[after],
                    "cancel": to_json({"version": "1.0", "deleteSurface": {"surfaceId": outbound["surfaceId"]}}),
                    "inbound": to_json(late or args["inboundResponse"]) if late or "inboundResponse" in args else None,
                    "result": to_json((case.get("expect") or {}).get("result")), "late": late is not None}}


def rpc_binding_value(scenario):
    component = scenario.get("component")
    observe = scenario.get("observe") or {"componentId": (component or {}).get("id"), "property": "text"}
    for item in scenario.get("components") or [component]:
        if item.get("id") == observe["componentId"]:
            return item.get(observe["property"])
    return None


def rpc_binding_case(case, record, catalogs):
    scenario = case["args"]["uiBindingScenario"]
    expect = case.get("expect") or {}
    outbound = expect["outboundCall"]["callAgentFunction"]["callFunction"]
    answer = {"value": scenario["inboundResponseValue"]} if "inboundResponseValue" in scenario else {"error": scenario["inboundResponseError"]}
    checked = "validationResult" in expect
    respond = {"respond": {"call": 0, **answer}, "expectValues": [expect["validationResult"] if checked else expect.get("resolvedValue")]}
    if "surfaceError" in expect:
        respond["expectErrors"] = [expect["surfaceError"]]
    first = {"evaluate": rpc_binding_value(scenario), "expectOutbound": [outbound], "expectValues": [expect.get("initialValue")]}
    if checked:
        rule = scenario["component"]["checks"][0]
        first = {"evaluate": rule["condition"], "as": "check", "rule": rule, "expectOutbound": [outbound]}
    routed = {"name": case["name"], "catalogs": [{"catalogId": scenario["catalogId"], "localFunctions": []}],
              "surface": {"catalogId": scenario["catalogId"]}, "steps": [first, respond]}
    record["action"] = "route_agent_function"
    return build_route_case(routed, record, catalogs)


def rpc_double(name, spec):
    written = (spec.get("effect") or {}).get("setData")
    effect = {"version": "1.0", "updateDataModel": {"surfaceId": "main", "path": written["path"], "value": written.get("value")}}
    return {"name": name, "effect": to_json(effect) if written else None, "code": None, "message": None}


def rpc_action_case(case, record, catalogs):
    scenario = case["args"]["uiActionFallbackScenario"]
    locals_ = scenario.get("localFunctions") or {}
    expect = case.get("expect") or {}
    outbound = expect["outboundCall"]["callAgentFunction"]["callFunction"]
    answer = {"value": scenario["inboundResponseValue"]} if "inboundResponseValue" in scenario else {"error": scenario["inboundResponseError"]}
    respond = {"respond": {"call": 0, **answer}, "expectReturns": [expect["result"]] if "result" in expect else []}
    respond.update({"expectErrors": [expect["surfaceError"]]} if "surfaceError" in expect else {})
    respond.update({"expectData": expect["dataModel"]} if "dataModel" in expect else {})
    agents = {name: {"returnType": spec.get("returnType", "any")} for name, spec in locals_.items()}
    routed = {"name": case["name"], "catalogs": [{"catalogId": scenario["catalogId"], "localFunctions": [], "agentFunctions": agents}],
              "surface": {"catalogId": scenario["catalogId"]}, "doubles": [rpc_double(name, spec) for name, spec in locals_.items()],
              "steps": [{"evaluate": scenario["actionPayload"]["functionCall"], "as": "action", "expectOutbound": [outbound]}, respond]}
    record["action"] = "route_agent_function"
    return build_route_case(routed, record, catalogs)


def build_rpc_case(case, record, catalogs):
    args = case.get("args") or {}
    if "uiBindingScenario" in args:
        return rpc_binding_case(case, record, catalogs)
    if "uiActionFallbackScenario" in args:
        return rpc_action_case(case, record, catalogs)
    inapplicable = [RPC_NOT_APPLICABLE[key] for key in RPC_NOT_APPLICABLE if key in args or key in (args.get("outboundCall") or {})]
    if inapplicable:
        record.update(status="skip", reason=inapplicable[0])
        return record
    message, outbound = args.get("message"), args.get("outboundCall")
    primary, version = rpc_primary(case, message, outbound)
    built, reason = (rpc_outbound(case, outbound, primary), None) if outbound else rpc_inbound(case, message)
    if reason:
        record.update(status="notimpl", reason=reason)
        return record
    setup = rpc_setup(case, primary, outbound)
    components = "renderTemplate" in called_names(message or {})
    record.update(catalogs=rpc_catalogs(case, catalogs, primary, version, components), strict=True)
    if "rpc" in built:
        record.update(action="rpc", rpc=built["rpc"], steps=[{"messages": setup, "error": None, "surfaces": [], "allowed": -1}])
        return record
    step = {"messages": setup + [to_json(message)], "error": built["error"], "surfaces": [], "allowed": -1}
    record.update(steps=[step])
    return record


def written_payload(pieces, size):
    out = []
    for text, repeat, separator in pieces:
        out.append(separator.join(text.replace("{i}", str(i)) for i in range(size)) if repeat else text)
    return "".join(out)


def longest_list(messages):
    longest = 0
    for message in messages:
        for component in (message.get("updateComponents") or {}).get("components") or []:
            longest = max([longest] + [len(value) for key, value in component.items() if isinstance(value, list) and key != "children"])
    return longest


def id_arena_need(messages):
    ids = set()
    for message in messages:
        for component in (message.get("updateComponents") or {}).get("components") or []:
            ids.add(component.get("id"))
            ids.update(child for child in component.get("children") or [] if isinstance(child, str))
    return sum(ID_BLOCK_HEADER + len(ident.encode()) for ident in ids if isinstance(ident, str))


def build_scaling_case(case, record, catalogs):
    if case.get("operation") != "process_messages":
        record.update(status="notimpl", reason=f"timed operation {case.get('operation')}")
        return record
    pieces = []
    for piece in case["payload"]:
        if isinstance(piece, str):
            pieces.append((piece, False, ""))
        else:
            pieces.append((piece["repeat"], True, piece.get("separator", "")))
    messages = json.loads(written_payload(pieces, max(case["sizes"])))
    longest = longest_list(messages)
    need = id_arena_need(messages)
    if need > ID_ARENA_BYTES:
        record.update(status="notimpl", reason=f"{need} bytes of component ids alive at once, past the componentIdBytes cap of "
                                               f"{ID_ARENA_BYTES} (docs/limits.md, protocol_id_arena_bytes)")
        return record
    if longest >= VALUE_OPS_CAP:
        record.update(status="notimpl", reason=f"a static list of {longest} entries is one property value of {longest + 1} ops, past the "
                                               f"declared valueOps cap of {VALUE_OPS_CAP} (docs/limits.md, records_cap_program_ops)")
        return record
    relaxed = (case.get("args") or {}).get("validation_config") == "relaxed"
    found = [entry for path in case.get("catalogPaths") or [] for entry in catalogs.from_path(path, "1.0")]
    record.update(action="scaling", catalogs=found, strict=relaxed, steps=[],
                  scaling={"pieces": pieces, "sizes": case["sizes"], "max_ratio": case["max_ratio"], "allowed": 7 if relaxed else -1})
    return record


def probe_catalog(kind):
    schema = {"catalogId": PROBE_CATALOG, "protocolVersion": "1.0",
              "components": {"Probe": {"type": "object", "properties": {"value": {"$ref": f"common_types.json#/$defs/{kind}"}}}}}
    return [{"id": PROBE_CATALOG, "version": "1.0", "document": schema},
            {"id": "c", "version": "1.0", "document": {"catalogId": "c", "protocolVersion": "1.0", "components": {}}}]


def surface_message(surface, catalog, components=None, **extra):
    body = {"surfaceId": surface, "catalogId": catalog, **extra}
    if components is not None:
        body["components"] = components
    return {"version": "1.0", "createSurface": body}


def common_extensions(surface, value):
    message = surface_message(surface, "basic", metadata={"extensions": value})
    return [message], {"id": surface, "exists": True, "metadata": {"extensions": value}}


def common_component_id(surface, value):
    component = {"id": value, "component": "Text", "text": "x"}
    return [surface_message(surface, "basic", [component])], {"id": surface, "exists": True, "components": [component]}


def common_component(surface, value):
    component = {**value, "component": "Text", "text": "x"} if isinstance(value, dict) else value
    expected = {key: item for key, item in component.items() if key != "@metadata"} if isinstance(value, dict) else None
    return [surface_message(surface, "basic", [component])], {"id": surface, "exists": True, "components": [expected]}


def common_response(surface, value):
    return [{"version": "1.0", "agentFunctionResponse": value}], None


def common_index(surface, value):
    components = [{"id": "root", "component": "List", "children": {"componentId": "row", "path": "/items"}},
                  {"id": "row", "component": "Text", "text": value}]
    return [surface_message(surface, "basic", components, dataModel={"items": [1]})], {"id": surface, "exists": True}


def held_form(value, catalog):
    if isinstance(value, list):
        return [held_form(item, catalog) for item in value]
    if not isinstance(value, dict):
        return value
    if isinstance(value.get("@call"), str) and value["@call"] != "@index":
        return {"@call": value["@call"], "args": held_form(value.get("args") or {}, catalog), "catalogId": value.get("catalogId", catalog)}
    if "@path" in value:
        return value
    return {(key[1:] if key.startswith("@@") else key): held_form(item, catalog) for key, item in value.items()}


def referenced_ids(value):
    if isinstance(value, list):
        return [item for item in value if isinstance(item, str)]
    return [value["componentId"]] if isinstance(value, dict) and isinstance(value.get("componentId"), str) else []


def common_probe(surface, value):
    others = [{"id": ident, "component": "Probe"} for ident in referenced_ids(value)]
    components = [{"id": "root", "component": "Probe", "value": value}] + others
    expected = [{"id": "root", "component": "Probe", "value": held_form(value, PROBE_CATALOG)}] + others
    return [surface_message(surface, PROBE_CATALOG, components)], {"id": surface, "exists": True, "components": expected}


COMMON_CONTEXTS = {"Extensions": common_extensions, "ComponentId": common_component_id, "ComponentCommon": common_component,
                   "FunctionResponse": common_response, "IndexSystemFunction": common_index, "DynamicValue": common_probe,
                   "FunctionCall": common_probe, "ChildList": common_probe}
NOT_APPLICABLE_TYPES = {"Surface": "the Surface container is never sent: createSurface instantiates it and agent_to_renderer.json "
                                   "forbids the component type Surface, so JUI holds no Surface value to validate"}


def build_common_type_case(case, record):
    definition = case.get("definition")
    if definition in NOT_APPLICABLE_TYPES:
        record.update(status="skip", reason="not applicable: " + NOT_APPLICABLE_TYPES[definition])
        return record
    if definition not in COMMON_CONTEXTS:
        record.update(status="notimpl", reason=f"common type {definition}")
        return record
    steps = []
    for index, step in enumerate(case.get("steps") or []):
        messages, surface = COMMON_CONTEXTS[definition](f"s{index}", step["value"])
        error = expected_error(step.get("expectError"))
        expected = [] if error or surface is None else [expected_surface(surface)]
        steps.append({"messages": [to_json(message) for message in messages], "error": error, "surfaces": expected,
                      "allowed": 7, "catalogs": None})
    catalogs = [{"id": "basic", "version": "1.0", "document": None}] + probe_catalog(definition)
    record.update(catalogs=catalogs, steps=steps, strict=True)
    return record


def expected_surface(surface):
    return {"id": surface["id"], "exists": surface.get("exists"), "send_data_model": None, "components": surface.get("components"),
            "data_model": None, "metadata": surface.get("metadata")}


CATALOG_NOT_APPLICABLE = {
    "to_json": "JUI never writes a catalog back out: its tables are compiled from the catalog file by tools/catalog/gen.py and keep "
               "only what validation needs; inline catalogs are sent as the host's own text",
    "round_trip": "JUI has no Catalog.toJson: its tables are compiled from the catalog file and keep only what validation needs",
    "validation_schema": "JUI generates no validation schema: tools/catalog/gen.py compiles the catalog into tables "
                         "(conformance/README.md lets an SDK of another shape list the case as a divergence)",
    "derive": "deriving a catalog is an agent SDK call (catalog pruning); a JUI renderer registers whole catalogs",
}
CATALOG_EXPECT_KEYS = {"catalogId", "protocolVersion", "components", "functions", "matchesBuiltinCatalog", "selfContained",
                       "validComponents", "invalidComponents", "componentMetadata"}
CATALOG_REASONS = {
    "test_v10_catalog_from_json_leaf_defs": "only pattern is missing: the tables check minimum, maximum and one level of nested "
                                            "object schemas (required, closed), but a string's pattern needs the regex of core/eval, "
                                            "which the protocol links once core's regex is split into its own library",
}
OTHER_CATALOG = "other-catalog"


def catalog_document(case, a2ui_dir):
    if "catalogPath" in case:
        data = (a2ui_dir / case["catalogPath"]).read_bytes()
        return json.loads(data), catalog_gen.catalog_hash(data)
    return case.get("catalog"), 0


def entry_names(listing):
    return list(listing.keys()) if isinstance(listing, dict) else list(listing or [])


def function_expectations(listing):
    rows = []
    for name in entry_names(listing):
        meta = listing[name] if isinstance(listing, dict) and isinstance(listing[name], dict) else {}
        returns = catalog_gen.KINDS.index(catalog_gen.RETURN_KINDS[meta["returnType"]]) if "returnType" in meta else -1
        callers = catalog_gen.CALLERS[meta["allowedCallers"]] if "allowedCallers" in meta else -1
        rows.append((name, returns, callers))
    return rows


def component_steps(expect, catalog_id):
    steps = []
    for valid, key in ((True, "validComponents"), (False, "invalidComponents")):
        for index, component in enumerate(expect.get(key) or []):
            surface = f"{'valid' if valid else 'invalid'}_{index}"
            message = surface_message(surface, catalog_id, [component])
            error = None if valid else {"category": "ValidationError", "code": None, "surface_id": surface, "path": None,
                                        "function_call_id": None}
            steps.append({"messages": [to_json(message)], "error": error, "surfaces": [], "allowed": 7, "catalogs": None})
    return steps


def catalog_check(case, document, catalog_id, a2ui_dir):
    expect = case.get("expect") or {}
    error = case.get("expectError")
    try:
        catalog_gen.check_catalog(document, catalog_id, "1.0")
        refusal = None
    except catalog_gen.CatalogError as problem:
        refusal = str(problem)
    return {"refusal": refusal, "refused": error is not None, "message": (error or {}).get("message"),
            "catalog_id": expect.get("catalogId"), "version": normalize_version(expect.get("protocolVersion")),
            "components": entry_names(expect["components"]) if "components" in expect else None,
            "functions": function_expectations(expect["functions"]) if "functions" in expect else None,
            "builtin": bool(expect.get("matchesBuiltinCatalog")),
            "metadata": [(name, to_json(value) if value is not None else None) for name, value in (expect.get("componentMetadata") or {}).items()],
            "contained": -1 if "selfContained" not in expect else int(catalog_gen.is_self_contained(document) == expect["selfContained"])}


def build_catalog_case(case, record, catalogs):
    if case["action"] in CATALOG_NOT_APPLICABLE:
        record.update(status="skip", reason="not applicable: " + CATALOG_NOT_APPLICABLE[case["action"]])
        return record
    expect = case.get("expect") or {}
    extra = sorted(set(expect) - CATALOG_EXPECT_KEYS)
    version = normalize_version(expect.get("protocolVersion"))
    if version not in (None, "1.0"):
        record.update(status="skip", reason=f"protocol version {version} (the version the case expects the catalog to load with)")
        return record
    if extra or case["name"] in CATALOG_REASONS:
        record.update(status="notimpl", reason=CATALOG_REASONS.get(case["name"]) or f"expect key {extra[0]}")
        return record
    document, digest = catalog_document(case, catalogs.a2ui_dir)
    catalog_id = case.get("catalogId") or (document or {}).get("catalogId")
    check = catalog_check(case, document, catalog_id, catalogs.a2ui_dir)
    found = []
    if check["refusal"] is None:
        loaded = catalog_gen.extend(copy.deepcopy(document)) if check["builtin"] else document
        found = [{"id": catalog_id, "version": "1.0", "document": loaded, "hash": digest},
                 {"id": OTHER_CATALOG, "version": "1.0", "document": {"catalogId": OTHER_CATALOG, "components": {}}}]
    record.update(action="catalog", catalogs=found, strict=True, catalog=check,
                  steps=component_steps(expect, catalog_id) if check["refusal"] is None else [])
    return record


VALUE_MODES = {"exact": "value_exact", "validity": "value_validity", "parts": "value_parts"}
CHECK_FUNCTIONS = {"required", "regex", "length", "numeric", "email"}


def value_error(error):
    if not error:
        return None
    return dict(expected_error(error), message=error.get("message"))


def value_mode(case):
    if case.get("function") in CHECK_FUNCTIONS and isinstance(case.get("expect"), bool):
        return "validity"
    return "exact"


def evaluation_surface(case, catalogs):
    if "surface" not in case and "catalogPaths" not in case:
        return {"catalogId": "basic"}, [catalogs.basic("basic")]
    surface = {key: value for key, value in (case.get("surface") or {}).items() if key == "catalogId"}
    return surface, [entry for path in case.get("catalogPaths") or [] for entry in catalogs.from_path(path, "1.0")[:1]]


SELECT_SURFACE_ERROR = "CatalogError"


def select_catalogs(args, catalogs):
    surface = args.get("surface") or {}
    versions = {name: normalize_version((spec or {}).get("protocolVersion")) or "1.0" for name, spec in (args.get("catalogs") or {}).items()}
    return [catalogs.inline({"catalogId": name}, name, versions.get(name, "1.0")) for name in surface.get("supportedCatalogIds") or []]


def select_components(args):
    components = []
    for ident, spec in (args.get("components") or {}).items():
        item = {key: value for key, value in spec.items() if key != "catalogId"}
        item.update({"id": ident, **({"@catalogId": spec["catalogId"]} if "catalogId" in spec else {})})
        components.append(item)
    if "functionCall" in args:
        components.append({"id": "probe", "component": "Probe", "@catalogId": PROBE_CATALOG, "value": args["functionCall"]})
    for name, spec in (args.get("catalogs") or {}).items():
        if normalize_version((spec or {}).get("protocolVersion")) not in (None, "1.0"):
            components.append({"id": f"uses_{name}", "component": "Probe", "@catalogId": name})
    return components


def select_expectation(case, args, surface_id):
    if "expectSelected" not in case:
        return []
    components = select_components(args)
    last = components[-1]
    own = None if case["expectSelected"] == (args.get("surface") or {}).get("defaultCatalogId") else case["expectSelected"]
    wanted = {"value": {**last["value"], "catalogId": case["expectSelected"]}} if last["id"] == "probe" else {"@catalogId": own}
    return [{"id": surface_id, "exists": True, "send_data_model": None, "components": [dict(wanted, id=last["id"])], "data_model": None,
             "metadata": None, "subset": True, "checks": None}]


def build_select_case(case, record, catalogs):
    args = case.get("args") or {}
    surface = args.get("surface") or {}
    surface_id = surface.get("id", "main")
    update = {"version": "1.0", "updateComponents": {"surfaceId": surface_id, "components": select_components(args)}}
    category = (case.get("expectError") or {}).get("category")
    step = {"messages": [to_json(surface_message(surface_id, surface.get("defaultCatalogId"))), to_json(update)],
            "error": expected_error(case["expectError"]) if category == SELECT_SURFACE_ERROR else None,
            "surfaces": select_expectation(case, args, surface_id), "allowed": 7, "catalogs": None, "values": []}
    record.update(action="validate", catalogs=select_catalogs(args, catalogs) + probe_catalog("DynamicValue")[:1], steps=[step],
                  strict=False)
    return record


def build_evaluate_case(case, record, catalogs):
    call = {"@call": case["function"], "args": case.get("args") or {}}
    if "catalogId" in case:
        call["catalogId"] = case["catalogId"]
    surface, found = evaluation_surface(case, catalogs)
    component = {"id": "root", "component": "Probe", "@catalogId": PROBE_CATALOG, "value": call}
    message = surface_message("main", surface.get("catalogId"), **({"dataModel": case["dataModel"]} if "dataModel" in case else {}))
    if "catalogId" not in surface:
        del message["createSurface"]["catalogId"]
    update = {"version": "1.0", "updateComponents": {"surfaceId": "main", "components": [component]}}
    category = (case.get("expectError") or {}).get("category")
    error = expected_error(case["expectError"]) if category == "CatalogError" else None
    values = [] if error else [{"surface": "main", "component": "root", "property": "value", "mode": value_mode(case),
                                "expect": to_json(case.get("expect")), "error": value_error(case.get("expectError")),
                                "call": to_json(call)}]
    step = {"messages": [to_json(message), to_json(update)], "error": error, "surfaces": [], "allowed": 7, "catalogs": None,
            "values": values}
    record.update(action="validate", catalogs=found + probe_catalog("DynamicValue")[:1], steps=[step], strict=True)
    return record


def build_template_case(case, record, catalogs):
    text = {"@call": "formatString", "args": {"value": case["input"]}}
    component = {"id": "root", "component": "Text", "text": text}
    message = surface_message("main", "basic", [component])
    raw_error = case.get("expect_error") or case.get("expectError")
    error = None
    if raw_error:
        error = {"category": "ValidationError", "code": "VALIDATION_FAILED", "surface_id": None, "path": None, "function_call_id": None,
                 "message": raw_error.get("message") if isinstance(raw_error, dict) else None}
    values = [] if error else [{"surface": "main", "component": "root", "property": "text", "mode": "parts",
                                "expect": to_json(template_parts(case.get("expect"))), "error": None}]
    step = {"messages": [to_json(message)], "error": error, "surfaces": [], "allowed": -1, "catalogs": None, "values": values}
    record.update(action="validate", catalogs=[catalogs.basic("basic")], steps=[step], strict=False)
    return record


def template_part(part):
    if not isinstance(part, dict):
        return part
    if "path" in part:
        return {"@path": part["path"]}
    call = {"@call": part["call"], "args": {key: template_part(value) for key, value in (part.get("args") or {}).items()}}
    return call


def template_parts(parts):
    return [template_part(part) for part in parts or []]


def declared_attributes(messages):
    declared = {}
    for message in messages:
        body = message.get("createSurface") or message.get("updateComponents") if isinstance(message, dict) else None
        for component in (body or {}).get("components") or []:
            attributes = component.get("@accessibility", component.get("accessibility")) if isinstance(component, dict) else None
            if isinstance(attributes, dict):
                declared.setdefault(component.get("id"), set()).update(attributes)
    return declared


def created_surface(messages, known):
    for message in messages:
        body = message.get("createSurface") if isinstance(message, dict) else None
        if isinstance(body, dict) and isinstance(body.get("surfaceId"), str):
            return body["surfaceId"]
    return known


CORE_ROLES = {"none", "text", "button", "group", "img", "checkbox", "textbox", "list", "listitem", "separator", "status", "alert", "dialog",
              "tablist", "tab", "tabpanel", "menu", "menuitem", "navigation", "heading", "link", "radio", "switch", "slider",
              "progressbar", "tooltip"}
CORE_ATTRIBUTES = {"role", "checked"}


def accessibility_expectations(tree, declared):
    components, core = [], False
    for ident, expected in tree.items():
        extra = sorted(set(expected) - ACCESSIBILITY_ATTRIBUTES - CORE_ATTRIBUTES)
        if extra:
            return None, False, f"the accessibility tree's {extra[0]} is not in the core's frame entries (core/a11y)"
        if expected.get("role", "none") not in CORE_ROLES:
            return None, False, f"the core has no {expected['role']} role (sdk_role_*) for {ident}"
        inferred = {key for key in expected if key in CORE_ATTRIBUTES or key not in declared.get(ident, set())}
        entry = {"@accessibility": {key: value for key, value in expected.items() if key not in inferred}}
        if inferred:
            entry["@accessibility"]["@core"] = {key: expected[key] for key in sorted(inferred)}
            core = True
        components.append({"id": ident, **entry})
    return components, core, None


def build_accessibility_case(case, record, catalogs):
    declared = declared_attributes(all_messages(case))
    pairs = [(step.get("messages") or [], step.get("assertions") or {}) for step in case.get("steps") or []]
    pairs = pairs or [(case.get("messages") or [], case.get("assertions") or {})]
    steps, surface, engine = [], None, False
    for raw, assertions in pairs:
        messages = unbatched(raw)
        surface = created_surface(messages, surface)
        components, core, reason = accessibility_expectations(assertions.get("accessibilityTree") or {}, declared)
        engine = engine or core
        if reason:
            record.update(status="notimpl", reason=reason)
            return record
        expected = {"id": surface, "exists": True, "send_data_model": None, "components": components, "data_model": None,
                    "metadata": None, "accessibility": True}
        steps.append({"messages": [to_json(message) for message in messages], "error": None, "surfaces": [expected], "allowed": -1,
                      "catalogs": None})
    record.update(action="accessibility", catalogs=catalogs.for_case(case), steps=steps, strict=False,
                  expected=to_json({"rows": True}) if engine else None)
    return record


ROUTE_AS = {None: "route_as_binding", "binding": "route_as_binding", "check": "route_as_check", "action": "route_as_action",
            "event": "route_as_event"}
ROUTE_STATIC = ("not applicable: the call is a static reference in the message, which a2ui_protocol.md (Execution boundary "
                "verification) has refused at message validation with VALIDATION_FAILED; the routing steps' EXPRESSION_ERROR is for "
                "dynamic references. The specification says both for this call, JUI follows the static rule (lead decision, as for "
                "functions evaluate_function)")
ROUTE_NOT_APPLICABLE = {
    "test_agent_routing_malformed_event_context_value":
        "not applicable: the context value {\"@unknown\": 1} breaks the single-@ directive rule (a2ui_protocol.md, Functions: a key "
        "matching ^@([^@]|$) that is not a directive is rejected by renderers and validators; common_types.json DynamicValue), so the "
        "message carrying the action is refused on arrival with VALIDATION_FAILED, as reserved_keys "
        "test_disallowed_unknown_single_at_key requires, and the action never reaches evaluation",
    "test_agent_routing_non_json_argument_fails_locally":
        "not applicable: JUI receives a FunctionCall only as JSON text and its data model holds JSON values, so no argument can be "
        "NaN or an infinity",
}
for static in ("test_agent_routing_system_function_is_not_routed", "test_agent_routing_schema_only_function_with_invalid_arguments_is_not_sent",
               "test_agent_routing_failed_schema_only_argument_stops_enclosing_function", "test_agent_routing_agent_only_function_is_refused",
               "test_agent_routing_refused_call_in_action_is_expression_error"):
    ROUTE_NOT_APPLICABLE[static] = ROUTE_STATIC


def route_catalog(catalogs, entry):
    basic = catalogs.basic_document.get("functions") or {}
    functions = {name: basic[name] for name in entry.get("localFunctions") or [] if name in basic}
    for name, spec in (entry.get("agentFunctions") or {}).items():
        declared = {"type": "object", "properties": {"args": spec.get("args") or {"type": "object"}}}
        declared.update({key: spec[key] for key in ("returnType", "requiresUserActivation", "allowedCallers") if key in spec})
        functions[name] = declared
    unions = {key: value for key, value in (catalogs.basic_document.get("$defs") or {}).items() if key not in UNIONS}
    document = {**catalogs.basic_document, "catalogId": entry["catalogId"], "components": [], "functions": functions, "$defs": unions}
    return {"id": entry["catalogId"], "version": "1.0", "document": document}


def route_probes(values, first):
    components = [{"id": f"p{first + i}", "component": "Probe", "@catalogId": PROBE_CATALOG, "value": value} for i, value in enumerate(values)]
    return to_json({"version": "1.0", "updateComponents": {"surfaceId": "main", "components": components}})


def route_evaluate(step, first):
    held = step["evaluate"]
    if step.get("as") != "event":
        return {"message": route_probes([held], first), "count": 1, "keys": [], "has_message": False, "name": None}
    context = held.get("context") or {}
    values = list(context.values()) + ([held["userMessage"]] if "userMessage" in held else [])
    return {"message": route_probes(values, first), "count": len(values), "keys": list(context.keys()),
            "has_message": "userMessage" in held, "name": held.get("name")}


def route_answer(step):
    body = step["respond"]
    return to_json({"value": body.get("value")}) if "error" not in body else to_json({"error": body["error"]})


def route_outbound(step, surface_catalog):
    if "expectOutbound" not in step:
        return None
    return to_json([{"@call": item.get("@call"), "catalogId": item.get("catalogId", surface_catalog), "args": item.get("args") or {}}
                    for item in step["expectOutbound"]])


def route_step(step, first, surface_catalog):
    built = {"kind": "route_evaluate", "as": ROUTE_AS[step.get("as")], "message": None, "count": 0, "keys": [], "has_message": False,
             "name": None, "call": 0, "answer": None, "outbound": route_outbound(step, surface_catalog),
             "any_order": bool(step.get("outboundInAnyOrder")),
             "errors": to_json([{key: item[key] for key in ("code", "message", "functionCallId") if key in item}
                                for item in step["expectErrors"]])
             if "expectErrors" in step else None,
             "values": to_json(step["expectValues"]) if "expectValues" in step else None,
             "actions": to_json(step["expectActions"]) if "expectActions" in step else None,
             "rule": to_json(step["rule"]) if "rule" in step else None,
             "returns": to_json(step["expectReturns"]) if "expectReturns" in step else None,
             "data": to_json(step["expectData"]) if "expectData" in step else None, "inactive": bool(step.get("inactive"))}
    if "evaluate" in step:
        built.update(route_evaluate(step, first))
    elif "respond" in step:
        built.update(kind="route_respond", call=step["respond"].get("call", 0), answer=route_answer(step))
    elif "updateData" in step:
        update = step["updateData"]
        message = {"version": "1.0", "updateDataModel": {"surfaceId": "main", "path": update.get("path", "/"), "value": update.get("value")}}
        built.update(kind="route_update", message=to_json(message))
    elif step.get("cancelSurfaceCalls"):
        built.update(kind="route_cancel")
    else:
        built.update(kind="route_delete", message=to_json({"version": "1.0", "deleteSurface": {"surfaceId": "main"}}))
    return built


def build_route_case(case, record, catalogs):
    if case.get("name") in ROUTE_NOT_APPLICABLE:
        record.update(status="skip", reason=ROUTE_NOT_APPLICABLE[case["name"]])
        return record
    surface = case.get("surface") or {}
    create = surface_message("main", surface.get("catalogId"))
    if "catalogId" not in surface:
        del create["createSurface"]["catalogId"]
    setup = [to_json(create)]
    if "dataModel" in case:
        setup.append(to_json({"version": "1.0", "updateDataModel": {"surfaceId": "main", "path": "/", "value": case["dataModel"]}}))
    steps, first = [], 0
    for step in case.get("steps") or []:
        built = route_step(step, first, surface.get("catalogId"))
        first += built["count"]
        steps.append(built)
    locals_ = [f"{entry['catalogId']} {' '.join(entry.get('localFunctions') or [])}" for entry in case.get("catalogs") or []]
    found = [route_catalog(catalogs, entry) for entry in case.get("catalogs") or []] + probe_catalog("DynamicValue")[:1]
    record.update(action="route", catalogs=found, strict=False,
                  route={"steps": steps, "listener": surface.get("outboundListener", True) is not False, "setup": setup, "locals": locals_,
                         "doubles": case.get("doubles") or []})
    return record


DISPATCH_V09 = ("a v0.9 action: a bare name shorthand or a context value bound with a v0.9 path or call key, which A2UI v1.0 "
                "reads as a literal object")
DISPATCH_CATALOG = "dispatch_catalog"
DISPATCH_INVALID = ("not applicable: the case dispatches an action no A2UI v1.0 message can carry (an event without a string name, "
                    "or a userMessage that is not a DynamicString); common_types.json Action makes such a message invalid, so a renderer "
                    "refuses it on arrival with VALIDATION_FAILED (a2ui_protocol.md, Validation) and never holds the action to dispatch")


def dispatch_v09(payload):
    event = payload.get("event")
    if not isinstance(event, dict):
        return "functionCall" not in payload
    context = event.get("context") or {}
    return any(isinstance(value, dict) and ("path" in value or "call" in value) for value in context.values())


def dispatch_invalid(payload):
    event = payload.get("event") or {}
    return not isinstance(event.get("name"), str) or not isinstance(event.get("userMessage", ""), str)


def dispatch_components(source, action, scope):
    button = {"id": source, "component": "Button", "child": "dispatch_label", "action": action}
    label = {"id": "dispatch_label", "component": "Text", "text": "Go"}
    if scope is None:
        return [{"id": "root", "component": "Column", "children": [source]}, button, label]
    parent = scope.rsplit("/", 1)[0] or "/"
    return [{"id": "root", "component": "Column", "children": {"componentId": source, "path": parent}}, button, label]


def dispatch_doubles(case):
    call = case["actionPayload"]["functionCall"]
    args = call.get("args") or {}
    if call.get("@call") == "incrementCounter":
        path = args.get("path", "/count")
        current = (case.get("dataModel") or {}).get(path.strip("/"), 0)
        written = {"version": "1.0", "updateDataModel": {"surfaceId": "main", "path": path, "value": current + args.get("step", 1)}}
        return [{"name": "incrementCounter", "effect": to_json(written), "code": None, "message": None}]
    failing = {"name": "failingAction", "effect": None, "code": "EXECUTION_ERROR", "message": "Action execution failed."}
    return [failing] if call.get("@call") == "failingAction" else []


def dispatch_call_case(case, record, catalogs):
    doubles = dispatch_doubles(case)
    agents = {held["name"]: {"returnType": "void"} for held in doubles}
    step = {"evaluate": case["actionPayload"]["functionCall"], "as": "action", "inactive": case.get("userActivation") is False,
            "expectErrors": [{key: value for key, value in case["expectError"].items() if key != "surfaceId"}] if "expectError" in case else []}
    step.update({"expectData": case["expectDataModel"]} if "expectDataModel" in case else {})
    routed = {"name": case["name"], "catalogs": [{"catalogId": DISPATCH_CATALOG, "localFunctions": ["openUrl"], "agentFunctions": agents}],
              "surface": {"catalogId": DISPATCH_CATALOG}, "doubles": doubles, "steps": [step]}
    routed.update({"dataModel": case["dataModel"]} if "dataModel" in case else {})
    record["action"] = "route_agent_function"
    return build_route_case(routed, record, catalogs)


def build_dispatch_case(case, record, catalogs):
    payload = case.get("actionPayload") or {}
    if case_version(case) is None and dispatch_v09(payload):
        record.update(status="skip", reason=f"protocol version 0.9: {DISPATCH_V09}")
        return record
    if "functionCall" in payload and "metadata" not in case:
        return dispatch_call_case(case, record, catalogs)
    if dispatch_invalid(payload):
        record.update(status="skip", reason=DISPATCH_INVALID)
        return record
    surface, source, scope = case.get("surfaceId", "main"), case.get("sourceComponentId", "dispatch_button"), case.get("scope")
    extra = {"dataModel": case["dataModel"]} if "dataModel" in case else {}
    create = surface_message(surface, catalogs.basic_id, **extra)
    update = {"version": "1.0", "updateComponents": {"surfaceId": surface, "components": dispatch_components(source, payload, scope)}}
    spec = {"surface": surface, "source": source, "scope": scope or "", "dispatched": case.get("expectDispatched"),
            "metadata": to_json(case["metadata"]) if "metadata" in case else None, "refused": "expectError" in case}
    step = {"messages": [to_json(create), to_json(update)], "error": None, "surfaces": [], "allowed": -1, "catalogs": None,
            "values": []}
    record.update(action="dispatch", catalogs=[catalogs.basic(catalogs.basic_id)], steps=[step], strict=True, expected=to_json(spec))
    return record


NODE_SURFACE = "s"
NODE_OPS = {"update_components", "set_data", "process_messages", "write", "invoke"}
NODE_REASONS = {
    "remove_component": "A2UI v1.0 has no message that removes one component definition",
    "dispose": "disposing a resolver is an SDK call; JUI's tree lives as long as its surface",
}


def node_component(component):
    item = dict(component)
    if "metadata" in item:
        item["@metadata"] = item.pop("metadata")
    return item


def node_fixture(case, catalogs):
    fixture = yaml.safe_load((catalogs.a2ui_dir / "conformance" / case["fixture"]).read_text()) or {}
    path = posixpath.normpath(posixpath.join("conformance", fixture.get("catalog") or BASIC_PATH))
    catalog = catalogs.from_path(path, "1.0")[0]
    return fixture, catalog


def node_setup(fixture, catalog_id):
    if fixture.get("surface") is False:
        return []
    body = {"surfaceId": NODE_SURFACE, "catalogId": catalog_id}
    if fixture.get("data"):
        body["dataModel"] = fixture["data"]
    if fixture.get("components"):
        body["components"] = [node_component(component) for component in fixture["components"]]
    return [{"version": "1.0", "createSurface": body}]


def node_parent(position):
    parts = position.split("/")
    if len(parts) > 1 and parts[-1].isdigit():
        parts = parts[:-1]
    return "/".join(parts[:-1]) if len(parts) > 1 else None


def node_order(positions):
    order = [position for position in positions if node_parent(position) is None]
    for position in order:
        below = [item for item in positions if node_parent(item) == position]
        order.extend(sorted(below, key=lambda item: int(item.rsplit("/", 1)[1]) if item.rsplit("/", 1)[1].isdigit() else 0))
    return order


def node_reference(value):
    if isinstance(value, list):
        return len(value) > 0 and all(node_reference(item) for item in value)
    return isinstance(value, dict) and set(value) == {"node"}


def node_props(props):
    values, actions = [], []
    for name, value in (props or {}).items():
        if isinstance(value, dict) and set(value) == {"action"}:
            actions.append(name)
        elif node_reference(value):
            continue
        elif isinstance(value, dict) and set(value) == {"value", "writable"}:
            values.append({"name": name, "value": value["value"], "bound": value["writable"]})
        else:
            values.append({"name": name, "value": value})
    return values, actions


def node_entry(spec, parent):
    values, actions = node_props(spec.get("props"))
    entry = {"parent": parent, "props": values, "actions": actions}
    for key, name in (("component_id", "id"), ("type", "type"), ("data_path", "data")):
        if key in spec:
            entry[name] = spec[key]
    if "metadata" in spec:
        entry["metadata"] = spec["metadata"]
    return entry


def node_counts(order, counts):
    return [counts.get(position) for position in order]


def node_expect(expect):
    nodes = expect.get("nodes") or {}
    order = node_order(list(nodes))
    index = {position: i for i, position in enumerate(order)}
    entries = [node_entry(nodes[position] or {}, index.get(node_parent(position), -1)) for position in order]
    emitted = expect.get("emissions") or {}
    spec = {"nodes": entries, "emissions": [emitted.get(position, 0) for position in order],
            "metadata": [(expect.get("metadata_emissions") or {}).get(position, 0) for position in order],
            "same": [index[position] for position in expect.get("same_nodes") or [] if position in index],
            "data": [{"path": path, "value": value} for path, value in (expect.get("data") or {}).items()]}
    if "created_emissions" in expect:
        spec["created"] = node_counts(order, expect["created_emissions"])
    return spec, index


def node_messages(step):
    if step["op"] == "update_components":
        return [{"version": "1.0", "updateComponents": {"surfaceId": NODE_SURFACE,
                                                         "components": [node_component(item) for item in step["components"]]}}]
    if step["op"] == "set_data":
        body = {"surfaceId": NODE_SURFACE, "value": step.get("value")}
        if step.get("path") is not None:
            body["path"] = step["path"]
        return [{"version": "1.0", "updateDataModel": body}]
    return list(step.get("messages") or []) if step["op"] == "process_messages" else []


def node_step(messages, spec):
    return ({"messages": [to_json(message) for message in messages], "error": None, "surfaces": [], "allowed": -1, "catalogs": None,
             "values": []}, spec)


def node_write(step, before):
    return {"node": before.get(step["node"], -1), "property": step["property"], "value": to_json(step.get("value"))}


def node_invoke(step, before):
    events = (step.get("expect") or {}).get("events") or []
    event = events[0] if len(events) == 1 else {}
    dispatched = {"name": event.get("name"), "sourceComponentId": event.get("source_component_id"), "context": event.get("context") or {},
                  "metadata": event.get("metadata")}
    return {"node": before.get(step["node"], -1), "metadata": to_json(step["metadata"]) if "metadata" in step else None,
            "refused": False, "dispatched": dispatched}


def node_reason(case):
    for step in case.get("steps") or []:
        if step.get("op") not in NODE_OPS:
            return NODE_REASONS.get(step.get("op"), f"operation {step.get('op')}")
    return None


def boolean_schema(schema):
    if not isinstance(schema, dict):
        return False
    if schema.get("type") == "boolean" or str(schema.get("$ref", "")).endswith("/DynamicBoolean"):
        return True
    return any(boolean_schema(item) for key in ("oneOf", "anyOf") for item in schema.get(key) or [])


def node_booleans(catalog):
    components = (catalog.get("document") or {}).get("components") or {}
    found = {name: [key for key, schema in (spec.get("properties") or {}).items() if boolean_schema(schema)]
             for name, spec in components.items() if isinstance(spec, dict)}
    return {name: keys for name, keys in found.items() if keys}


def build_nodes_case(case, record, catalogs):
    reason = node_reason(case)
    if reason is not None:
        record.update(status="notimpl", reason=reason)
        return record
    fixture, catalog = node_fixture(case, catalogs)
    first, index = node_expect(case.get("expect") or {})
    steps = [node_step(node_setup(fixture, catalog["id"]), first)]
    for step in case.get("steps") or []:
        spec, after = node_expect(step.get("expect") or {})
        if step["op"] == "write":
            spec["write"] = node_write(step, index)
        if step["op"] == "invoke":
            spec["invoke"] = node_invoke(step, index)
        steps.append(node_step(node_messages(step), spec))
        index = after
    expected = {"surface": NODE_SURFACE, "booleans": node_booleans(catalog), "steps": [spec for _, spec in steps]}
    record.update(action="nodes", catalogs=[catalog], steps=[step for step, _ in steps], strict=True, expected=to_json(expected))
    return record


VIEW_KEYS = {"id", "type", "children", "state", "occupiesLayout"}
VIEW_STATES = {"pending", "resolved", "unknown-type", "cyclic"}
VIEW_EXPECTS = {"expectViewTree", "expectDataModel", "expectOutbound", "expectSameViewIdentity", "expectNewViewIdentity",
                "expectThemeAbsent", "expectErrors", "expectDisposedNodes", "expectSurfaceRemoved", "expectActiveSubscriptions",
                "expectActions", "expectAccessibilityTree"}
VIEW_REASONS = {
    "programmatic_invoke": "a programmatic invoke is an SDK call; JUI runs an action only from user input",
    "unmount_surface": "unmounting a view is a UI framework call; JUI's tree lives as long as its surface",
    "checks": "a node's validation state (isValid, validationErrors) is the component's, read through @checks, which the "
              "runner does not yet expose per node",
}
VIEW_CHECKS = {"isValid", "validationErrors", "validationResults"}
VIEW_CORE = {
    "accessibility_attributes_and_implicit_label_override":
        "the core does not name a button, link, tab, menu item, option or tree item without a name from its content "
        "(core/components/basic/src/controls.c gives Button sdk_slot_count; core/frame/src/names.c names only menu, group and "
        "dialog triggers; #544 would cost +560 stripped bytes on arm64_android and +212 gz bytes on wasm32)",
}
VIEW_LOCAL = ("the input changes the component's own state (a selected tab), not a bound value; the runner writes inputs through "
              "a value binding only")


def view_flat(tree):
    order, positions = [(tree, -1, "root")], {}
    for index, (node, _, position) in enumerate(order):
        positions[position] = index
        children = node.get("children") or []
        for child_index, child in enumerate(children):
            order.append((child, index, f"{position}/children/{child_index}"))
            if len(children) == 1:
                positions[f"{position}/child"] = len(order) - 1
    return order, positions


def view_entry(node, parent):
    entry = {"parent": parent, "props": [{"name": key, "value": value} for key, value in node.items() if key not in VIEW_KEYS],
             "actions": []}
    entry.update({name: node[key] for key, name in (("id", "id"), ("type", "type")) if key in node})
    entry.update({"pending": node["state"] == "pending"} if "state" in node else {})
    entry.update({"occupies": node["occupiesLayout"]} if "occupiesLayout" in node else {})
    return entry


def view_errors(step):
    errors = [item.get("error") for item in step.get("expectOutbound") or []]
    if "expectOutbound" not in step and step.get("expectErrors") == []:
        return []
    if not errors or not all(isinstance(error, dict) for error in errors) or len(errors) != len(step.get("expectErrors", errors)):
        return None
    return [[to_json({key: value})[1:-1] for key, value in error.items() if isinstance(value, str)] for error in errors]


def view_target(case, ident):
    components = [item for message in all_messages(case) if isinstance(message, dict)
                  for body in (message.get("createSurface"), message.get("updateComponents")) if isinstance(body, dict)
                  for item in body.get("components") or []]
    return next((item for item in components if item.get("id") == ident), {})


def same_json_value(left, right):
    if isinstance(left, bool) or isinstance(right, bool):
        return type(left) is type(right) and left == right
    if isinstance(left, dict) and isinstance(right, dict):
        return left.keys() == right.keys() and all(same_json_value(left[key], right[key]) for key in left)
    if isinstance(left, list) and isinstance(right, list):
        return len(left) == len(right) and all(same_json_value(first, second) for first, second in zip(left, right))
    return left == right


def view_gesture_actions(step):
    outbound = step.get("expectOutbound")
    actions = step.get("expectActions")
    if not outbound:
        return actions
    if not isinstance(outbound, list) or not isinstance(actions, list) or len(outbound) != len(actions):
        return None
    merged = []
    for item, expected in zip(outbound, actions):
        action = item.get("action") if isinstance(item, dict) and set(item) <= {"version", "action"} else None
        if not isinstance(action, dict) or not isinstance(expected, dict) or item.get("version", "1.0") != "1.0":
            return None
        if any(key in expected and not same_json_value(expected[key], value) for key, value in action.items()):
            return None
        merged.append({**expected, **action})
    return merged


def view_a11y_reason(tree):
    for ident, expected in tree.items():
        extra = sorted(set(expected) - ACCESSIBILITY_ATTRIBUTES - CORE_ATTRIBUTES)
        if extra:
            return f"the accessibility tree's {extra[0]} is not in the core's frame entries (core/a11y)"
        if expected.get("role", "none") not in CORE_ROLES:
            return f"the core has no {expected['role']} role (sdk_role_*) for {ident}"
    return None


def view_reason(case):
    if case.get("name") in VIEW_CORE:
        return VIEW_CORE[case["name"]]
    for step in case.get("steps") or []:
        if step.get("op") == "user_input" and "value" not in view_target(case, step.get("targetNode")):
            return VIEW_LOCAL
        for key in [step.get("op")] + [key for key in step if key.startswith("expect") and key not in VIEW_EXPECTS]:
            if key in VIEW_REASONS:
                return VIEW_REASONS[key]
        a11y_reason = view_a11y_reason(step.get("expectAccessibilityTree") or {})
        if a11y_reason:
            return a11y_reason
        flat, _ = view_flat(step.get("expectViewTree") or {})
        if any(VIEW_CHECKS & set(node) for node, _, _ in flat):
            return VIEW_REASONS["checks"]
        if any(node.get("state", "pending") not in VIEW_STATES for node, _, _ in flat):
            return f"a node state the core does not report ({next(node['state'] for node, _, _ in flat if node.get('state', 'pending') not in VIEW_STATES)})"
        if step.get("expectActiveSubscriptions", 0) != 0:
            return "a non-zero listener count is an SDK's reactive bookkeeping; the core re-reads a mounted node's bindings each frame"
        if step.get("expectErrors") and view_errors(step) is None:
            return "the errors a step expects come without their outbound error messages"
        gesture = step.get("op") == "user_gesture" and "expectActions" in step and view_gesture_actions(step) is not None
        if step.get("expectOutbound") and not gesture and (step.get("op") != "process_messages" or view_errors(step) is None):
            return "the outbound messages of this step are neither errors nor the actions of a gesture"
    return None


def view_a11y(tree):
    entries = []
    for ident, expected in tree.items():
        core = {key: value for key, value in expected.items() if key in ("label", "role", "checked")}
        model = {key: value for key, value in expected.items() if key not in core}
        entries.append({"id": ident, "model": model, **({"core": core} if core else {})})
    return entries


def view_expect(step):
    flat, positions = view_flat(step.get("expectViewTree") or {})
    spec = {"nodes": [view_entry(node, parent) for node, parent, _ in flat] if "expectViewTree" in step else None,
            "same": [positions[item] for item in step.get("expectSameViewIdentity") or [] if item in positions],
            "fresh": [positions[item] for item in step.get("expectNewViewIdentity") or [] if item in positions],
            "data": [{"path": "", "value": step["expectDataModel"]}] if "expectDataModel" in step else [],
            "silent": step.get("expectOutbound") == [], "errors": view_errors(step) if step.get("op") == "process_messages" else None}
    themes = [key for message in step.get("messages") or [] if isinstance(message, dict)
              for key in ((message.get("createSurface") or {}).get("theme") or {})]
    if step.get("expectThemeAbsent") and themes:
        spec["absent"] = themes[0]
    if "expectAccessibilityTree" in step:
        spec["a11y"] = view_a11y(step["expectAccessibilityTree"])
    if step.get("op") == "user_gesture":
        spec["tap"] = step.get("targetNode")
    if "expectActions" in step:
        spec["actions"] = view_gesture_actions(step) if step.get("op") == "user_gesture" else step["expectActions"]
    spec.update(gone=step.get("expectDisposedNodes") or [], removed=bool(step.get("expectSurfaceRemoved"))
                or step.get("expectActiveSubscriptions") == 0)
    if step.get("op") == "user_input":
        spec["input"] = {"id": step.get("targetNode"), "property": "value", "value": to_json(step.get("inputValue"))}
    return spec


def view_surface(case):
    for message in all_messages(case):
        body = message.get("createSurface") if isinstance(message, dict) else None
        if isinstance(body, dict):
            return body.get("surfaceId")
    return "main"


VIEW_NOT_APPLICABLE = ("not applicable: unmount_surface is a UI framework's view call with no A2UI message; a JUI surface has "
                       "no view apart from itself, and its mounted nodes go with deleteSurface (delete_surface_unmounts_view)")
INCREMENT_FUNCTION = {
    "type": "object",
    "allowedCallers": "rendererOnly",
    "properties": {
        "@call": {"const": "incrementCounter"},
        "args": {
            "type": "object",
            "properties": {
                "path": {"type": "string"},
                "step": {"type": "number"},
                "amount": {"type": "number"},
            },
        },
    },
    "required": ["@call"],
}


def calls_function(value, target):
    if isinstance(value, dict):
        return value.get("@call") == target or any(calls_function(item, target) for item in value.values())
    if isinstance(value, list):
        return any(calls_function(item, target) for item in value)
    return False


def declares_function(case, target):
    for catalog in case.get("catalogs") or []:
        schema = catalog.get("catalogSchema", catalog) if isinstance(catalog, dict) else {}
        if target in (schema.get("functions") or {}):
            return True
    return False


def uses_increment_counter(case):
    return not declares_function(case, "incrementCounter") and any(calls_function(message, "incrementCounter") for message in all_messages(case))


def basic_with_increment(catalog):
    document = copy.deepcopy(catalog["document"])
    document.setdefault("functions", {})["incrementCounter"] = copy.deepcopy(INCREMENT_FUNCTION)
    branches = ((document.get("$defs") or {}).get("anyFunction") or {}).get("oneOf")
    if isinstance(branches, list):
        branches.append({"$ref": "#/functions/incrementCounter"})
    return dict(catalog, document=document, hash=catalog_gen.catalog_hash(to_json(document).encode("utf-8")))


def build_view_case(case, record, catalogs):
    if any(step.get("op") == "unmount_surface" for step in case.get("steps") or []):
        record.update(status="skip", reason=VIEW_NOT_APPLICABLE)
        return record
    reason = view_reason(case)
    if reason is not None:
        record.update(status="notimpl", reason=reason)
        return record
    catalog_list = catalogs.for_case(case)
    if any(item.get("code") == "UNKNOWN_COMPONENT_TYPE" for step in case.get("steps") or [] for item in step.get("expectErrors") or []):
        catalog_list = [catalogs.inline({"catalogId": catalogs.basic_id}, catalogs.basic_id, "1.0") if item["id"] == catalogs.basic_id
                        else item for item in catalog_list]
    increment = uses_increment_counter(case)
    if increment:
        catalog_list = [basic_with_increment(item) if item["id"] == catalogs.basic_id and item.get("document") is not None else item
                        for item in catalog_list]
    steps = [node_step(node_messages(step), view_expect(step)) for step in case.get("steps") or []]
    cycles = any(item.get("code") == "CYCLIC_REFERENCE" for step in case.get("steps") or [] for item in step.get("expectErrors") or [])
    for step, _ in steps:
        step["allowed"] = ALLOWANCES["allowDanglingReferences"] | ALLOWANCES["allowOrphanComponents"] | (PROTOCOL_ALLOW_CYCLES if cycles else 0)
    booleans = {}
    for catalog in catalog_list:
        booleans.update(node_booleans(catalog))
    expected = {"surface": view_surface(case), "booleans": booleans, "steps": [spec for _, spec in steps]}
    if increment:
        expected["increment"] = True
    record.update(action="nodes", catalogs=catalog_list, steps=[step for step, _ in steps], strict=case.get("strictMode", True),
                  expected=to_json(expected))
    return record


def build_case(suite, case, catalogs):
    action = case.get("action")
    version = case_version(case) or fixture_version(case, catalogs)
    record = {"suite": suite, "name": case.get("name"), "action": action, "status": "run", "reason": None}
    if version not in (None, "1.0") and action != "data_model":
        record.update(status="skip", reason=f"protocol version {version}")
        return record
    if action in NOT_APPLICABLE_ACTIONS:
        record.update(status="skip", reason="not applicable: " + NOT_APPLICABLE_ACTIONS[action])
        return record
    if action in NOT_IMPLEMENTED_ACTIONS:
        record.update(status="notimpl", reason=NOT_IMPLEMENTED_ACTIONS[action])
        return record
    if action not in SUPPORTED_ACTIONS:
        record.update(status="notimpl", reason=f"action {action}")
        return record
    if action == "evaluate_function":
        return build_evaluate_case(case, record, catalogs)
    if action == "dispatch_action":
        return build_dispatch_case(case, record, catalogs)
    if action == "select_catalog":
        return build_select_case(case, record, catalogs)
    if action == "resolve_nodes":
        return build_nodes_case(case, record, catalogs)
    if action == "render_surface":
        return build_view_case(case, record, catalogs)
    if action == "route_agent_function":
        return build_route_case(case, record, catalogs)
    if action == "parse_expression_template":
        return build_template_case(case, record, catalogs)
    if action == "accessibility_check":
        return build_accessibility_case(case, record, catalogs)
    if action == "get_renderer_capabilities":
        return build_capabilities_case(case, record, catalogs)
    if action == "get_renderer_data_model":
        return build_data_model_case(case, record, catalogs)
    if action == "handle_rpc":
        return build_rpc_case(case, record, catalogs)
    if action == "measure_growth":
        return build_scaling_case(case, record, catalogs)
    if action in ("from_json", "to_json", "round_trip", "validation_schema", "derive"):
        return build_catalog_case(case, record, catalogs)
    if action == "validate_common_type":
        record = build_common_type_case(case, record)
        if record["status"] == "run":
            record["catalogs"][0] = catalogs.basic("basic")
        return record
    if case.get("name") in DATA_NOT_APPLICABLE:
        record.update(status="skip", reason=DATA_NOT_APPLICABLE[case["name"]])
        return record
    if action == "data_model":
        steps, reason = build_data_case(case)
        record.update(initial=initial_message(case.get("initial")), watch=case.get("watch") or [])
    else:
        record["catalogs"] = catalogs.for_case(case)
        steps, reason = build_message_case(case, catalogs, record["catalogs"])
        record["expected"] = to_json({"rows": True}) if template_row(case) else None
    if reason:
        record.update(status="notimpl", reason=reason)
        return record
    record.update(steps=steps, strict=strict_for(case))
    return record


class Emitter:
    def __init__(self):
        self.lines = []
        self.catalog_names = {}
        self.counter = 0

    def name(self, prefix):
        self.counter += 1
        return f"{prefix}_{self.counter}"

    def text(self, text):
        if text is None:
            return "NULL"
        if len(text.encode("utf-8")) < LITERAL_CAP:
            return c_string(text)
        name = self.name("text")
        body = ", ".join("'\\%03o'" % byte for byte in text.encode("utf-8"))
        self.lines.append(f"static const char {name}[] = {{{body}, 0}};")
        return name

    def string_array(self, items):
        name = self.name("strings")
        body = "".join(self.text(item) + ", " for item in items)
        self.lines.append(f"static const char *const {name}[] = {{{body}NULL}};")
        return name

    def catalog_entry(self, catalog):
        if catalog.get("builtin"):
            return "&" + catalog["builtin"]
        key = to_json(catalog)
        if key not in self.catalog_names:
            name = self.name("catalog")
            tables = catalog_gen.catalog_tables(catalog["document"], catalog["id"], catalog["version"], catalog.get("hash", 0))
            definition = self.text(catalog.get("definition"))
            lines, _ = catalog_gen.emit_catalog(tables, name, "static ", "static ", definition)
            self.lines.extend(lines)
            self.catalog_names[key] = name
        return "&" + self.catalog_names[key]

    def catalogs(self, catalogs):
        if not catalogs:
            return "NULL"
        entries = ", ".join(self.catalog_entry(catalog) for catalog in catalogs)
        name = self.name("catalogs")
        self.lines.append(f"static const ProtocolCatalog *const {name}[] = {{{entries}}};")
        return name

    def error(self, error):
        if not error:
            return "NULL"
        name = self.name("error")
        self.lines.append(
            f"static const ConformanceError {name} = {{{c_string(error['category'])}, {c_string(error['code'])}, "
            f"{c_string(error['surface_id'])}, {c_string(error['path'])}, {c_string(error['function_call_id'])}, "
            f"{self.text(error.get('message'))}}};"
        )
        return "&" + name

    def component_list(self, components):
        if components is None:
            return "NULL", -1
        entries = []
        for component in components:
            if not isinstance(component, dict):
                continue
            properties = {key: value for key, value in component.items() if key not in ("id", "@metadata")}
            entries.append(f"{{{c_string(str(component.get('id')))}, {self.text(to_json(properties))}}}")
        if not entries:
            return "NULL", 0
        name = self.name("components")
        self.lines.append(f"static const ConformanceComponent {name}[] = {{{', '.join(entries)}}};")
        return name, len(entries)

    def surfaces(self, surfaces):
        if not surfaces:
            return "NULL"
        entries = []
        for surface in surfaces:
            components, count = self.component_list(surface["components"])
            exists = -1 if surface["exists"] is None else int(bool(surface["exists"]))
            send = -1 if surface["send_data_model"] is None else int(bool(surface["send_data_model"]))
            data = self.text(to_json(surface["data_model"])) if surface["data_model"] is not None else "NULL"
            metadata = self.text(to_json(surface["metadata"])) if surface["metadata"] is not None else "NULL"
            attributes = "true" if surface.get("accessibility") else "false"
            subset = "true" if surface.get("subset") else "false"
            checks = self.text(to_json(surface["checks"])) if surface.get("checks") else "NULL"
            entries.append(f"{{{c_string(surface['id'])}, {exists}, {send}, {components}, {count}, {data}, {metadata}, {attributes}, "
                           f"{subset}, {checks}}}")
        name = self.name("surfaces")
        self.lines.append(f"static const ConformanceSurface {name}[] = {{{', '.join(entries)}}};")
        return name

    def message_steps(self, steps):
        if not steps:
            return "NULL"
        entries = []
        for step in steps:
            messages = self.string_array(step["messages"])
            surfaces = self.surfaces(step["surfaces"])
            added = step.get("catalogs")
            values = step.get("values") or []
            entries.append(
                f"{{{messages}, {len(step['messages'])}, {self.error(step['error'])}, {surfaces}, {len(step['surfaces'])}, "
                f"{step['allowed']}, {self.catalogs(added)}, {len(added or [])}, {self.values(values)}, {len(values)}}}"
            )
        name = self.name("steps")
        self.lines.append(f"static const ConformanceStep {name}[] = {{{', '.join(entries)}}};")
        return name

    def values(self, values):
        if not values:
            return "NULL"
        entries = []
        for value in values:
            entries.append(f"{{{c_string(value['surface'])}, {c_string(value['component'])}, {c_string(value['property'])}, "
                           f"{VALUE_MODES[value['mode']]}, {self.text(value['expect'])}, {self.error(value['error'])}, "
                           f"{self.text(value.get('call'))}}}")
        name = self.name("values")
        self.lines.append(f"static const ConformanceValue {name}[] = {{{', '.join(entries)}}};")
        return name

    def data_steps(self, steps):
        entries = []
        for step in steps:
            notified = self.string_array(step["notified"]) if step["notified"] is not None else "NULL"
            notified_count = len(step["notified"]) if step["notified"] is not None else -1
            values = step["values"]
            paths = self.string_array(list(values.keys())) if values is not None else "NULL"
            texts = self.string_array([to_json(value) for value in values.values()]) if values is not None else "NULL"
            value_count = len(values) if values is not None else -1
            entries.append(
                f"{{{DATA_OPS[step['op']]}, {self.text(step['path'])}, {self.text(step['message'])}, {self.text(step['expect'])}, "
                f"{'true' if step['expect_absent'] else 'false'}, {EXPECT_TYPES[step['expect_type']]}, {self.error(step['error'])}, "
                f"{notified}, {notified_count}, {paths}, {texts}, {value_count}}}"
            )
        name = self.name("data_steps")
        self.lines.append(f"static const ConformanceDataStep {name}[] = {{{', '.join(entries)}}};")
        return name

    def ops(self, ops):
        if not ops:
            return "NULL"
        name = self.name("ops")
        body = ", ".join(f"{{{code}, {self.text(text)}, {float(number)!r}, {count}}}" for code, text, number, count in ops)
        self.lines.append(f"static const ConformanceOp {name}[] = {{{body}}};")
        return name

    def rpc(self, rpc):
        if rpc is None:
            return "NULL"
        name = self.name("rpc")
        mock = f"{{{self.ops(rpc.get('mock'))}, {len(rpc.get('mock') or [])}, NULL}}"
        call = f"{{{self.ops(rpc.get('call'))}, {len(rpc.get('call') or [])}, {self.text(rpc.get('function'))}}}"
        self.lines.append(
            f"static const ConformanceRpc {name} = {{{self.text(rpc.get('message'))}, {mock}, {self.text(rpc.get('mock_error'))}, "
            f"{self.text(rpc.get('response'))}, {self.text(rpc.get('call_id'))}, {call}, {self.text(rpc.get('outbound'))}, "
            f"{'true' if rpc.get('second') else 'false'}, {rpc.get('after', 'rpc_after_none')}, {self.text(rpc.get('cancel'))}, "
            f"{self.text(rpc.get('inbound'))}, {self.text(rpc.get('result'))}, {'true' if rpc.get('late') else 'false'}, "
            f"{'true' if rpc.get('evaluate') else 'false'}}};"
        )
        return "&" + name

    def doubles(self, doubles):
        if not doubles:
            return "NULL"
        rows = ", ".join(f"{{{self.text(held['name'])}, {self.text(held['effect'])}, {self.text(held['code'])}, {self.text(held['message'])}}}"
                         for held in doubles)
        name = self.name("doubles")
        self.lines.append(f"static const ConformanceRouteDouble {name}[] = {{{rows}}};")
        return name

    def route(self, route):
        if route is None:
            return "NULL"
        steps = []
        for step in route["steps"]:
            keys = self.string_array(step["keys"]) if step["keys"] else "NULL"
            steps.append(
                f"{{{step['kind']}, {step['as']}, {self.text(step['message'])}, {step['count']}, {keys}, "
                f"{'true' if step['has_message'] else 'false'}, {self.text(step['name'])}, {step['call']}, {self.text(step['answer'])}, "
                f"{self.text(step['outbound'])}, {'true' if step['any_order'] else 'false'}, {self.text(step['errors'])}, "
                f"{self.text(step['values'])}, {self.text(step['actions'])}, {self.text(step['rule'])}, {self.text(step['returns'])}, "
                f"{self.text(step['data'])}, {'true' if step['inactive'] else 'false'}}}")
        steps_name = self.name("route_steps")
        self.lines.append(f"static const ConformanceRouteStep {steps_name}[] = {{{', '.join(steps)}}};")
        name = self.name("route")
        self.lines.append(
            f"static const ConformanceRoute {name} = {{{steps_name}, {len(steps)}, {'true' if route['listener'] else 'false'}, "
            f"{self.string_array(route['setup'])}, {len(route['setup'])}, {self.string_array(route['locals'])}, {len(route['locals'])}, "
            f"{self.doubles(route['doubles'])}, {len(route['doubles'])}}};")
        return "&" + name

    def scaling(self, scaling):
        if scaling is None:
            return "NULL"
        pieces = ", ".join(f"{{{self.text(text)}, {'true' if repeat else 'false'}, {self.text(separator)}}}"
                           for text, repeat, separator in scaling["pieces"])
        table = self.name("pieces")
        self.lines.append(f"static const ConformancePiece {table}[] = {{{pieces}}};")
        name = self.name("scaling")
        small, large = scaling["sizes"]
        self.lines.append(f"static const ConformanceScaling {name} = {{{table}, {len(scaling['pieces'])}, {{{small}, {large}}}, "
                          f"{float(scaling['max_ratio'])!r}, {scaling['allowed']}}};")
        return "&" + name

    def catalog_check(self, check):
        if check is None:
            return "NULL"
        functions = check["functions"]
        rows = "NULL"
        if functions:
            rows = self.name("functions")
            body = ", ".join(f"{{{self.text(name)}, {returns}, {callers}}}" for name, returns, callers in functions)
            self.lines.append(f"static const ConformanceFunction {rows}[] = {{{body}}};")
        components = self.string_array(check["components"]) if check["components"] is not None else "NULL"
        metadata = check.get("metadata") or []
        names = self.string_array([item for item, _ in metadata]) if metadata else "NULL"
        values = self.name("metadata") if metadata else "NULL"
        if metadata:
            self.lines.append(f"static const char *const {values}[] = {{{', '.join(self.text(value) for _, value in metadata)}}};")
        name = self.name("check")
        self.lines.append(
            f"static const ConformanceCatalogCheck {name} = {{{self.text(check['refusal'])}, {'true' if check['refused'] else 'false'}, "
            f"{self.text(check['message'])}, {self.text(check['catalog_id'])}, {self.text(check['version'])}, {components}, "
            f"{-1 if check['components'] is None else len(check['components'])}, {rows}, {-1 if functions is None else len(functions)}, "
            f"{'true' if check['builtin'] else 'false'}, {check['contained']}, {names}, {values}, {len(metadata)}}};")
        return "&" + name

    def case(self, record):
        status = {"run": "case_run", "skip": "case_skipped", "notimpl": "case_not_implemented"}[record["status"]]
        actions = {"data_model": "action_data", "get_renderer_capabilities": "action_capabilities",
                   "get_renderer_data_model": "action_renderer_data_model", "rpc": "action_rpc", "scaling": "action_scaling",
                   "catalog": "action_catalog", "route": "action_route", "dispatch": "action_dispatch",
                   "nodes": "action_nodes"}
        action = actions.get(record["action"], "action_messages")
        catalogs, catalog_count, steps, data_steps, step_count, watch, watch_count = "NULL", 0, "NULL", "NULL", 0, "NULL", 0
        initial = "NULL"
        if record["status"] == "run" and record["action"] == "data_model":
            data_steps = self.data_steps(record["steps"])
            step_count = len(record["steps"])
            watch = self.string_array(record["watch"])
            watch_count = len(record["watch"])
            initial = self.text(record["initial"])
        elif record["status"] == "run" and record["action"] in ("get_renderer_capabilities", "scaling", "route"):
            catalogs = self.catalogs(record["catalogs"])
            catalog_count = len(record["catalogs"])
        elif record["status"] == "run":
            catalogs = self.catalogs(record["catalogs"])
            catalog_count = len(record["catalogs"])
            steps = self.message_steps(record["steps"])
            step_count = len(record["steps"])
        rpc = self.rpc(record.get("rpc")) if record["status"] == "run" else "NULL"
        scaling = self.scaling(record.get("scaling")) if record["status"] == "run" else "NULL"
        check = self.catalog_check(record.get("catalog")) if record["status"] == "run" else "NULL"
        route = self.route(record.get("route")) if record["status"] == "run" else "NULL"
        return (
            f"{{{c_string(record['suite'])}, {c_string(record['name'])}, {action}, {status}, {c_string(record['reason'])}, "
            f"{'true' if record.get('strict', False) else 'false'}, {catalogs}, {catalog_count}, {steps}, {data_steps}, "
            f"{step_count}, {initial}, {watch}, {watch_count}, {self.text(record.get('expected'))}, {c_string(record.get('version'))}, "
            f"{rpc}, {scaling}, {check}, {route}}}"
        )


def stored_case(path, basic_id):
    """The case of conformance/stored/NAME.json, a list of components: strict mode takes each of them, for a screen that is stored may be years old."""
    components = json.loads(path.read_text())
    packages = [f"catalogs/{found.parent.name}/catalog.json" for found in sorted((REPOSITORY / "catalogs").glob("*/catalog.json"))]
    surface = {"surfaceId": "stored", "catalogId": basic_id, "components": components}
    shown = {component["id"]: {"component": component["component"]} for component in components}
    return {"name": path.stem, "action": "process_messages", "protocolVersion": "1.0", "strictMode": True, "catalogPaths": [BASIC_PATH, *packages],
            "messages": [{"version": "1.0", "createSurface": surface}], "expect": {"surfaces": {"stored": {"components": shown}}}}


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: gen_cases.py A2UI_DIR OUT")
    a2ui_dir = pathlib.Path(sys.argv[1])
    output = pathlib.Path(sys.argv[2])
    catalogs = CatalogSet(a2ui_dir)
    emitter = Emitter()
    cases = []
    seen = {}
    for suite in SUITES:
        document = yaml.safe_load((a2ui_dir / "conformance" / "core" / f"{suite}.yaml").read_text())
        for case in document if isinstance(document, list) else []:
            key = (suite, case.get("name"))
            seen[key] = seen.get(key, 0) + 1
            if seen[key] > 1:
                case = dict(case, name=f"{case.get('name')}#{seen[key]}")
            cases.append(emitter.case(build_case(suite, case, catalogs)))
    own = CatalogSet(a2ui_dir, own_basic=True)
    for path in sorted(JUI_SUITES.glob("*.yaml")):
        for case in yaml.safe_load(path.read_text()) or []:
            cases.append(emitter.case(build_case(JUI_PREFIX + path.stem, case, own)))
    for path in sorted(STORED.glob("*.json")):
        cases.append(emitter.case(build_case(JUI_PREFIX + "stored", stored_case(path, own.basic_id), own)))
    header = ["#include <stddef.h>", "", '#include "conformance/tests/runner/runner.h"', '#include "rt/platform.h"', ""]
    footer = [
        f"static const ConformanceCase conformance_cases[] = {{{', '.join(cases)}}};",
        "",
        "int main(int argc, char **argv) {",
        f"    return runner_main(argc, argv, conformance_cases, {len(cases)});",
        "}",
        "",
    ]
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text("\n".join(header + emitter.lines + footer))
    print(f"generated {len(cases)} cases from {len(SUITES)} suites and {len(list(JUI_SUITES.glob('*.yaml')))} JUI suites")


if __name__ == "__main__":
    main()
