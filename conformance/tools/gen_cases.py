"""conformance/tools/gen_cases.py A2UI_DIR OUT: the A2UI conformance suites of an a2ui checkout as C tables.

Reads conformance/core/<suite>.yaml and the basic catalog of the checkout at A2UI_DIR and writes OUT (conformance/generated/cases.c,
git-ignored): one ConformanceCase per case (conformance/tests/runner/runner.h) and the ProtocolCatalog tables each case opens the
protocol with. YAML is read here only, never at run time; nothing of the checkout is committed.
"""

import json
import pathlib
import sys

import yaml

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

SUPPORTED_ACTIONS = {"validate", "process_messages", "data_model"}
EVALUATION_SUITES = {"expressions", "functions", "index_function"}
SURFACE_EXPECT_KEYS = {"exists", "components", "dataModel", "sendDataModel"}
BASIC_PATH = "catalogs/basic/v1/catalog.json"
BASIC_ALIASES = ["basic", "standard", "v1.0:basic"]
DATA_OPS = {"get": "data_op_get", "set": "data_op_set", "delete": "data_op_delete", "dispose": "data_op_dispose",
            "mutate_input": "data_op_mutate_input"}
EXPECT_TYPES = {None: "data_type_any", "list": "data_type_list", "object": "data_type_object", "map": "data_type_object"}
DATA_SURFACE = "data-model"
LITERAL_CAP = 4000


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


def required_properties(schema):
    found = []
    if not isinstance(schema, dict):
        return found
    for name in schema.get("required", []) or []:
        if name not in found:
            found.append(name)
    for part in schema.get("allOf", []) or []:
        for name in required_properties(part):
            if name not in found:
                found.append(name)
    return found


def composition(schema, key):
    value = schema.get(key) if isinstance(schema, dict) else None
    return [item for item in value if isinstance(item, str)] if isinstance(value, list) else []


def catalog_components(components):
    if isinstance(components, dict):
        return [
            (name, required_properties(schema), composition(schema, "allowedParents"), composition(schema, "allowedChildren"))
            for name, schema in components.items()
        ]
    if isinstance(components, list):
        return [(item, [], [], []) if isinstance(item, str) else (item.get("name"), [], [], []) for item in components]
    return []


class CatalogSet:
    def __init__(self, a2ui_dir):
        self.a2ui_dir = a2ui_dir
        basic = json.loads((a2ui_dir / BASIC_PATH).read_text())
        self.basic_id = basic["catalogId"]
        self.basic_components = catalog_components(basic["components"])

    def basic(self, catalog_id, version="1.0"):
        return {"id": catalog_id, "version": version, "components": self.basic_components}

    def from_path(self, path, version):
        document = json.loads((self.a2ui_dir / path).read_text())
        catalog_id = document.get("catalogId") or document.get("id") or "test-catalog"
        if catalog_id == self.basic_id or "basic/" in path:
            return [self.basic(catalog_id)]
        own_version = normalize_version(document.get("protocolVersion")) or version
        components = catalog_components(document.get("components"))
        found = [{"id": catalog_id, "version": own_version, "components": components}]
        if catalog_id != "test-catalog":
            found.append({"id": "test-catalog", "version": own_version, "components": components})
        return found

    def inline(self, spec, catalog_id, version):
        components = catalog_components(spec.get("components")) if spec.get("components") else self.basic_components
        own_version = normalize_version(spec.get("protocolVersion")) or version
        return {"id": catalog_id, "version": own_version, "components": components}

    def for_case(self, case):
        version = case_version(case) or "1.0"
        registry = {self.basic_id: self.basic(self.basic_id)}
        explicit = set()
        for alias in BASIC_ALIASES:
            registry[alias] = self.basic(alias, "0.9" if alias == "standard" else "1.0")
        single = case.get("catalog")
        if isinstance(single, dict) and isinstance(single.get("catalogSchema"), dict):
            single = {**single["catalogSchema"], "protocolVersion": single.get("protocolVersion")}
        if isinstance(single, dict) and ("components" in single or "catalogId" in single):
            catalog_id = single.get("catalogId") or f"catalog-{case.get('name')}"
            registry[catalog_id] = self.inline(single, catalog_id, version)
            explicit.add(catalog_id)
        for item in case.get("catalogs") or []:
            if isinstance(item, dict):
                schema = item.get("catalogSchema", item)
                catalog_id = schema.get("catalogId") or item.get("catalogId")
                if catalog_id:
                    registry[catalog_id] = self.inline(schema, catalog_id, normalize_version(item.get("protocolVersion")) or version)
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
                if isinstance(body, dict) and isinstance(body.get("catalogId"), str) and body["catalogId"] not in registry:
                    message_version = normalize_version(message.get("version")) or version
                    registry[body["catalogId"]] = self.basic(body["catalogId"], message_version)
        texts = [to_json(message) for message in all_messages(case)]
        named = [catalog for catalog in registry.values() if catalog["id"] in explicit]
        mentioned = [catalog for catalog in registry.values() if any(to_json(catalog["id"]) in text for text in texts)]
        return named + [catalog for catalog in mentioned if catalog not in named]


def all_messages(case):
    messages = []
    raw = case.get("messages") or case.get("payload") or []
    messages.extend(raw if isinstance(raw, list) else [raw])
    for step in case.get("steps") or []:
        raw = step.get("messages") or step.get("payload") or ([step["message"]] if "message" in step else [])
        messages.extend(raw if isinstance(raw, list) else [raw])
    return messages


def expected_error(error):
    if not error:
        return None
    if not isinstance(error, dict):
        return {"category": None, "code": None, "surface_id": None, "path": None}
    renderer = error.get("rendererError") or {}
    wire = renderer.get("error") if isinstance(renderer, dict) else None
    wire = wire if isinstance(wire, dict) else {}
    return {
        "category": error.get("category"),
        "code": wire.get("code") or error.get("code"),
        "surface_id": wire.get("surfaceId", error.get("surfaceId")),
        "path": wire.get("path", error.get("path")),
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
        if isinstance(components, dict):
            components = [dict(value, id=key) for key, value in components.items()]
        surfaces.append(
            {
                "id": surface_id,
                "exists": state.get("exists"),
                "send_data_model": state.get("sendDataModel"),
                "components": components,
                "data_model": state.get("dataModel"),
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


def build_message_case(case):
    steps = []
    for step in message_steps(case):
        if "addCatalogPaths" in step or "validationConfig" in step:
            return None, "step adds catalogs or validation config"
        raw = step.get("messages") or step.get("payload") or ([step["message"]] if "message" in step else [])
        raw = raw if isinstance(raw, list) else [raw]
        error = expected_error(step.get("expectError") or step.get("expect_error"))
        surfaces, reason = expected_surfaces(step.get("expect"))
        if reason:
            return None, reason
        steps.append({"messages": [to_json(message) for message in raw], "error": error, "surfaces": surfaces})
    return steps, None


def data_message(path, value):
    body = {"surfaceId": DATA_SURFACE, "path": path if path is not None else "/", "value": value}
    return to_json({"version": "1.0", "updateDataModel": body})


def initial_message(initial):
    body = {"surfaceId": DATA_SURFACE, "catalogId": DATA_SURFACE}
    if initial is not None:
        body["dataModel"] = initial
    return to_json({"version": "1.0", "createSurface": body})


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


def build_case(suite, case, catalogs):
    action = case.get("action")
    version = case_version(case)
    record = {"suite": suite, "name": case.get("name"), "action": action, "status": "run", "reason": None}
    if version not in (None, "1.0") and action != "data_model":
        record.update(status="skip", reason=f"protocol version {version}")
        return record
    if action not in SUPPORTED_ACTIONS:
        record.update(status="notimpl", reason=f"action {action}")
        return record
    if suite in EVALUATION_SUITES:
        record.update(status="notimpl", reason="expression and function evaluation is outside the protocol layer")
        return record
    if action == "data_model":
        steps, reason = build_data_case(case)
        record.update(initial=initial_message(case.get("initial")), watch=case.get("watch") or [])
    else:
        steps, reason = build_message_case(case)
        record["catalogs"] = catalogs.for_case(case)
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
        key = to_json(catalog)
        if key not in self.catalog_names:
            components = catalog["components"]
            names = self.string_array([component[0] for component in components])
            required_name = self.table("required", [component[1] for component in components], True)
            parents = self.table("parents", [component[2] for component in components], False)
            children = self.table("children", [component[3] for component in components], False)
            self.catalog_names[key] = f"{names}, {required_name}, {len(components)}, {parents}, {children}"
        return f"{{{c_string(catalog['id'])}, {self.catalog_names[key]}}}"

    def table(self, prefix, lists, always):
        if not always and not any(lists):
            return "NULL"
        name = self.name(prefix)
        body = "".join((self.string_array(items) if items or always else "NULL") + ", " for items in lists)
        self.lines.append(f"static const char *const *const {name}[] = {{{body}NULL}};")
        return name

    def catalogs(self, catalogs):
        if not catalogs:
            return "NULL"
        name = self.name("catalogs")
        entries = ", ".join(self.catalog_entry(catalog) for catalog in catalogs)
        self.lines.append(f"static const ProtocolCatalog {name}[] = {{{entries}}};")
        return name

    def error(self, error):
        if not error:
            return "NULL"
        name = self.name("error")
        self.lines.append(
            f"static const ConformanceError {name} = {{{c_string(error['category'])}, {c_string(error['code'])}, "
            f"{c_string(error['surface_id'])}, {c_string(error['path'])}}};"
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
            entries.append(f"{{{c_string(surface['id'])}, {exists}, {send}, {components}, {count}, {data}}}")
        name = self.name("surfaces")
        self.lines.append(f"static const ConformanceSurface {name}[] = {{{', '.join(entries)}}};")
        return name

    def message_steps(self, steps):
        entries = []
        for step in steps:
            messages = self.string_array(step["messages"])
            surfaces = self.surfaces(step["surfaces"])
            entries.append(
                f"{{{messages}, {len(step['messages'])}, {self.error(step['error'])}, {surfaces}, {len(step['surfaces'])}}}"
            )
        name = self.name("steps")
        self.lines.append(f"static const ConformanceStep {name}[] = {{{', '.join(entries)}}};")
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

    def case(self, record):
        status = {"run": "case_run", "skip": "case_skipped", "notimpl": "case_not_implemented"}[record["status"]]
        action = "action_data" if record["action"] == "data_model" else "action_messages"
        catalogs, catalog_count, steps, data_steps, step_count, watch, watch_count = "NULL", 0, "NULL", "NULL", 0, "NULL", 0
        initial = "NULL"
        if record["status"] == "run" and record["action"] == "data_model":
            data_steps = self.data_steps(record["steps"])
            step_count = len(record["steps"])
            watch = self.string_array(record["watch"])
            watch_count = len(record["watch"])
            initial = self.text(record["initial"])
        elif record["status"] == "run":
            catalogs = self.catalogs(record["catalogs"])
            catalog_count = len(record["catalogs"])
            steps = self.message_steps(record["steps"])
            step_count = len(record["steps"])
        return (
            f"{{{c_string(record['suite'])}, {c_string(record['name'])}, {action}, {status}, {c_string(record['reason'])}, "
            f"{'true' if record.get('strict', False) else 'false'}, {catalogs}, {catalog_count}, {steps}, {data_steps}, "
            f"{step_count}, {initial}, {watch}, {watch_count}}}"
        )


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
    print(f"generated {len(cases)} cases from {len(SUITES)} suites")


if __name__ == "__main__":
    main()
