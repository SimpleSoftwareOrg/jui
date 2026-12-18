"""tools/catalog/gen.py SCHEMA OUT [SYMBOL]: the validation tables of an A2UI catalog's JSON Schema as C data.

Reads the catalog definition SCHEMA (the basic catalog: catalogs/basic/v1/catalog.json of an a2ui checkout) with the standard
library only and writes OUT (protocol/catalogs/basic.c), const tables of protocol/catalogs/catalogs.h named after SYMBOL (default
basic): the catalog id and protocol version, each component's properties (name, value kind, enum values, required), whether its
schema is closed and checkable, its allowedParents and allowedChildren, and each function's arguments, return kind and callers.
conformance/tools/gen_cases.py imports this file to write the tables of the suites' own catalogs the same way.
Run with python3 -I. Exit 0: OUT written.
"""

import json
import pathlib
import sys

KINDS = [
    "any", "string", "number", "boolean", "dynamic_string", "dynamic_number", "dynamic_boolean", "dynamic_string_list",
    "dynamic_value", "component_id", "component_list", "child_list", "action", "enum", "dynamic_enum", "object", "array",
    "void", "validation",
]
COMMON_KINDS = {
    "DynamicString": "dynamic_string",
    "DynamicNumber": "dynamic_number",
    "DynamicBoolean": "dynamic_boolean",
    "DynamicStringList": "dynamic_string_list",
    "DynamicValue": "dynamic_value",
    "DataBinding": "dynamic_value",
    "FunctionCall": "dynamic_value",
    "ComponentId": "component_id",
    "Child": "component_id",
    "ChildList": "child_list",
    "Action": "action",
}
TYPE_KINDS = {"string": "string", "number": "number", "integer": "number", "boolean": "boolean", "object": "object", "array": "array"}
RETURN_KINDS = {"string": "string", "number": "number", "boolean": "boolean", "array": "array", "object": "object",
                "void": "void", "validationResult": "validation", "any": "any"}
ENVELOPE = {"id", "component", "@catalogId", "@accessibility", "@metadata", "@checks"}
CALLERS = {"rendererOnly": 1, "agentOnly": 2, "rendererOrAgent": 3}
PROPERTY_REQUIRED = 1
TYPE_DECLARED, TYPE_CLOSED, TYPE_CHECKABLE = 1, 2, 4
FUNCTION_CLOSED = 4
OPEN_COMPONENTS, OPEN_FUNCTIONS = 1, 2
WRAP = 150


def local(schema, document):
    seen = 0
    while isinstance(schema, dict) and isinstance(schema.get("$ref"), str) and schema["$ref"].startswith("#/") and seen < 16:
        target = document
        for part in schema["$ref"][2:].split("/"):
            target = target.get(part) if isinstance(target, dict) else None
        if not isinstance(target, dict):
            return schema
        schema = {**target, **{key: value for key, value in schema.items() if key != "$ref"}}
        seen += 1
    return schema


def common_kind(schema):
    reference = schema.get("$ref") if isinstance(schema, dict) else None
    if isinstance(reference, str) and "#/$defs/" in reference:
        return COMMON_KINDS.get(reference.rsplit("/", 1)[1])
    return None


def enum_of(schema):
    if isinstance(schema.get("enum"), list):
        return [str(value) for value in schema["enum"]]
    if "const" in schema:
        return [str(schema["const"])]
    return None


def branch_kind(branches, document):
    kinds = [classify(branch, document) for branch in branches]
    names = [kind for kind, _ in kinds]
    values = next((values for kind, values in kinds if kind == "enum"), None)
    if values is not None and all(kind in ("enum", "dynamic_value", "object") for kind in names):
        return "dynamic_enum", values
    if len(set(names)) == 1:
        return kinds[0]
    return "any", None


def array_kind(schema, document):
    items = local(schema.get("items"), document) if isinstance(schema.get("items"), dict) else None
    if items is not None and common_kind(items) == "component_id":
        return "component_list", None
    return "array", None


def classify(schema, document):
    schema = local(schema, document)
    if not isinstance(schema, dict) or not schema:
        return "any", None
    kind = common_kind(schema)
    if kind is not None:
        return kind, None
    values = enum_of(schema)
    if values is not None:
        return "enum", values
    for key in ("oneOf", "anyOf"):
        if isinstance(schema.get(key), list) and schema[key]:
            return branch_kind(schema[key], document)
    if isinstance(schema.get("allOf"), list) and schema["allOf"]:
        return classify(schema["allOf"][0], document)
    kind = TYPE_KINDS.get(schema.get("type"))
    if kind == "array":
        return array_kind(schema, document)
    return (kind or "any"), None


def object_parts(schema, document):
    schema = local(schema, document)
    parts = [schema]
    for part in schema.get("allOf", []) or []:
        parts.extend(object_parts(part, document))
    return parts


def is_checkable(schema, document):
    for part in object_parts(schema, document):
        if isinstance(part.get("properties"), dict) and ("@checks" in part["properties"] or "checks" in part["properties"]):
            return True
    for part in schema.get("allOf", []) or [] if isinstance(schema, dict) else []:
        reference = part.get("$ref", "") if isinstance(part, dict) else ""
        if reference.endswith("/Checkable"):
            return True
    return False


def is_closed(parts):
    return any(part.get("additionalProperties") is False or part.get("unevaluatedProperties") is False for part in parts)


def object_table(schema, document, skip):
    parts = object_parts(schema, document)
    required, properties, declared = [], {}, False
    for part in parts:
        if isinstance(part.get("properties"), dict):
            declared = True
            for name, value in part["properties"].items():
                if name not in skip:
                    properties[name] = classify(value, document)
        required.extend(name for name in part.get("required", []) or [] if name not in skip and name not in required)
    rows = [(name, kind, values, name in required) for name, (kind, values) in properties.items()]
    rows.extend((name, "any", None, True) for name in required if name not in properties)
    return rows, declared, is_closed(parts)


def names_of(schema, key):
    value = schema.get(key) if isinstance(schema, dict) else None
    return [item for item in value if isinstance(item, str)] if isinstance(value, list) else []


def component_entry(name, schema, document):
    if not isinstance(schema, dict):
        return {"name": name, "flags": 0, "properties": [], "parents": [], "children": []}
    rows, declared, closed = object_table(schema, document, ENVELOPE)
    flags = (TYPE_DECLARED if declared else 0) | (TYPE_CLOSED if closed else 0) | (TYPE_CHECKABLE if is_checkable(schema, document) else 0)
    return {"name": name, "flags": flags, "properties": rows, "parents": names_of(schema, "allowedParents"),
            "children": names_of(schema, "allowedChildren")}


def function_entry(name, schema, document):
    schema = local(schema, document) if isinstance(schema, dict) else {}
    arguments = local((schema.get("properties") or {}).get("args") or {}, document)
    rows, _, closed = object_table(arguments, document, set()) if isinstance(arguments, dict) else ([], False, False)
    callers = CALLERS.get(schema.get("allowedCallers"), CALLERS["rendererOnly"])
    returns = RETURN_KINDS.get(schema.get("returnType"), "any")
    return {"name": name, "flags": callers | (FUNCTION_CLOSED if closed else 0), "returns": returns, "arguments": rows}


def normalize_version(version):
    text = str(version) if version is not None else ""
    return text[1:] if text.startswith("v") else text


def catalog_tables(document, catalog_id=None, version=None):
    components = document.get("components")
    functions = document.get("functions")
    if isinstance(components, list):
        types = [component_entry(item if isinstance(item, str) else item.get("name"), None, document) for item in components]
    else:
        types = [component_entry(name, schema, document) for name, schema in (components or {}).items()]
    calls = [function_entry(name, schema, document) for name, schema in (functions or {}).items()] if isinstance(functions, dict) else []
    flags = (OPEN_COMPONENTS if components is None else 0) | (OPEN_FUNCTIONS if functions is None else 0)
    return {"id": catalog_id or document.get("catalogId"), "version": normalize_version(version or document.get("protocolVersion") or "1.0"),
            "types": types, "functions": calls, "flags": flags}


def c_string(text):
    out = ['"']
    for byte in text.encode("utf-8"):
        char = chr(byte)
        if char in '"\\':
            out.append("\\" + char)
        elif 0x20 <= byte < 0x7F and char != "?":
            out.append(char)
        else:
            out.append("\\%03o" % byte)
    out.append('"')
    return "".join(out)


class Pool:
    def __init__(self):
        self.offsets = {}
        self.texts = []
        self.size = 0
        self.names = []
        self.lists = {}

    def text(self, text):
        if text not in self.offsets:
            self.offsets[text] = self.size
            self.texts.append(text)
            self.size += len(text.encode("utf-8")) + 1
        return self.offsets[text]

    def name_list(self, items):
        key = tuple(items)
        if not items:
            return 0
        if key not in self.lists:
            self.lists[key] = len(self.names)
            self.names.extend(self.text(item) for item in items)
        return self.lists[key]


def wrapped(prefix, items, suffix):
    lines, line = [], prefix
    for item in items:
        if len(line) + len(item) + 2 > WRAP:
            lines.append(line.rstrip())
            line = "    "
        line += item + ", "
    lines.append(line.rstrip().rstrip(",") + suffix)
    return lines


def property_rows(rows, pool):
    out = []
    for name, kind, values, required in rows:
        first = pool.name_list(values or [])
        out.append(f"{{{pool.text(name)}, catalog_kind_{kind}, {PROPERTY_REQUIRED if required else 0}, {first}, {len(values or [])}}}")
    return out


def table_rows(tables, pool):
    properties, types, functions = [], [], []
    for entry in tables["types"]:
        first = len(properties)
        properties.extend(property_rows(entry["properties"], pool))
        parents, children = pool.name_list(entry["parents"]), pool.name_list(entry["children"])
        types.append(f"{{{pool.text(entry['name'])}, {entry['flags']}, {first}, {len(entry['properties'])}, {parents}, "
                     f"{len(entry['parents'])}, {children}, {len(entry['children'])}}}")
    for entry in tables["functions"]:
        first = len(properties)
        properties.extend(property_rows(entry["arguments"], pool))
        functions.append(f"{{{pool.text(entry['name'])}, catalog_kind_{entry['returns']}, {entry['flags']}, {first}, {len(entry['arguments'])}}}")
    return properties, types, functions


def array(lines, storage, ctype, name, rows):
    if not rows:
        return "NULL"
    lines.extend(wrapped(f"{storage}const {ctype} {name}[] = {{", rows, "};"))
    return name


def emit_catalog(tables, symbol, storage="static ", public=""):
    pool = Pool()
    properties, types, functions = table_rows(tables, pool)
    lines = []
    names = array(lines, storage, "uint16_t", f"{symbol}_names", [str(offset) for offset in pool.names])
    type_table = array(lines, storage, "CatalogType", f"{symbol}_types", types)
    property_table = array(lines, storage, "CatalogProperty", f"{symbol}_properties", properties)
    function_table = array(lines, storage, "CatalogFunction", f"{symbol}_functions", functions)
    strings = f"{symbol}_strings"
    lines.append(f"{storage}const char {strings}[] =")
    lines.extend(f"    {c_string(text)} \"\\000\"" for text in pool.texts)
    lines.append('    "";')
    fields = [c_string(tables["id"] or ""), c_string(tables["version"]), strings, names, type_table, property_table, function_table,
              str(len(tables["types"])), str(len(tables["functions"])), str(tables["flags"])]
    lines.extend(wrapped(f"{public}const ProtocolCatalog {symbol} = {{", fields, "};"))
    return lines, pool


def byte_count(tables):
    _, pool = emit_catalog(tables, "measure")
    properties, types, functions = table_rows(tables, Pool())
    return {"strings": pool.size + 1, "names": 2 * len(pool.names), "types": 16 * len(types), "properties": 8 * len(properties),
            "functions": 8 * len(functions)}


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit("usage: gen.py SCHEMA OUT [SYMBOL]")
    document = json.loads(pathlib.Path(sys.argv[1]).read_text())
    symbol = sys.argv[3] if len(sys.argv) == 4 else "basic"
    tables = catalog_tables(document)
    lines, _ = emit_catalog(tables, f"protocol_catalog_{symbol}", "static ", "")
    header = ["#include <stddef.h>", "", '#include "protocol/catalogs/catalogs.h"', ""]
    pathlib.Path(sys.argv[2]).write_text("\n".join(header + lines) + "\n")
    sizes = byte_count(tables)
    print(f"{sys.argv[2]}: {len(tables['types'])} components, {len(tables['functions'])} functions, "
          f"{sum(sizes.values())} bytes of tables ({', '.join(f'{key} {value}' for key, value in sizes.items())})")


if __name__ == "__main__":
    main()
