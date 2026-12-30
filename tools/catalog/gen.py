"""tools/catalog/gen.py SCHEMA OUT [SYMBOL [LAYOUT]]: the validation tables of an A2UI catalog's JSON Schema as C data.

Reads the catalog definition SCHEMA (the basic catalog: catalogs/basic/v1/catalog.json of an a2ui checkout; a JUI package catalog:
catalogs/<name>/catalog.json) with the standard library only and writes OUT (protocol/catalogs/basic.c,
protocol/catalogs/<name>.c), const tables of protocol/catalogs/catalogs.h named after SYMBOL (default basic; a package: its name):
the catalog id and protocol version, the catalog hash (the first 8 bytes, big-endian, of the SHA-256 of SCHEMA's bytes as read),
each component's properties (name, value kind, enum values, required, slot: the `key` of its records, its position in the list),
whether its schema is closed and checkable, its allowedParents and allowedChildren, its Child-typed locations (property-relative
pointer patterns, `*` for an array index), the members of an object property or of an array property's object items (name,
kind, required; the owning row closed when additionalProperties or unevaluatedProperties is false; one level: a member's own
object schema with a constraint stops gen.py), the minimum and maximum of number properties and members (a sparse bounds table, $ref
and allOf resolved), and each function's arguments, return kind and callers. LAYOUT, for a JUI package
catalog, is the output of `tools/packages/catalog.sh json SCHEMA` (docs/packages.md): a component property's slot is then the
layout's slot, `weight` 7, any other property (the Child-typed ones) none, 255, and the catalog's flags carry
catalog_package_layout (the protocol then sends a listed enumeration value as its index plus one, a number).
A value that is only a DataBinding has the kind binding (a data model path; no literal, no call); as one branch of a union it counts as dynamic_value.
For the basic catalog OUT also holds protocol_catalog_basic_extensions, JUI's Basic extension properties of basic_extensions.json
(which extend() adds to the schema) as JSON text, each component's property names, which protocol_capabilities advertises.
The catalog lane may regenerate the protocol's package tables (protocol/catalogs/<name>.c, the known.c listing) with this
command in the pull request that edits a schema: python3 -I tools/catalog/gen.py catalogs/<name>/catalog.json
protocol/catalogs/<name>.c <name> <(tools/packages/catalog.sh json catalogs/<name>/catalog.json). This generator stays the protocol
lane's.
A v1.0 catalog must pass the load rules of A2UI v1.0 first (check_catalog, else CatalogError): a catalogId; component, property,
function, argument and extension key names that are UAX #31 identifiers (str.isidentifier; the four @ envelope properties
aside); catalog and component metadata holding only extensions; requiresUserActivation only on rendererOnly functions; no
$ref outside the document but to common_types.json. Entries an anyComponent or anyFunction union of $defs leaves out are not
loaded.
conformance/tools/gen_cases.py imports this file to write the tables of the suites' own catalogs the same way.
Run with python3 -I. Exit 0: OUT written.
"""

import hashlib
import json
import math
import pathlib
import re
import sys

KINDS = [
    "any", "string", "number", "boolean", "dynamic_string", "dynamic_number", "dynamic_boolean", "dynamic_string_list",
    "dynamic_value", "component_id", "component_list", "child_list", "action", "enum", "dynamic_enum", "object", "array",
    "void", "validation", "binding",
]
COMMON_KINDS = {
    "DynamicString": "dynamic_string",
    "DynamicNumber": "dynamic_number",
    "DynamicBoolean": "dynamic_boolean",
    "DynamicStringList": "dynamic_string_list",
    "DynamicValue": "dynamic_value",
    "DataBinding": "binding",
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
STANDARD_MIXINS = {"@catalogId", "@accessibility", "@metadata", "@checks"}
COMMON_TYPES = "common_types.json"
CALLERS = {"rendererOnly": 1, "agentOnly": 2, "rendererOrAgent": 3}
PROPERTY_REQUIRED, PROPERTY_CLOSED, PROPERTY_MEMBERS, PROPERTY_BASIC_NAMES = 1, 2, 4, 8
NAME_BASIC_BIT = 0x8000
BOUND_MINIMUM, BOUND_MAXIMUM, BOUND_EXCLUSIVE_MINIMUM, BOUND_EXCLUSIVE_MAXIMUM = 1, 2, 4, 8
BOUND_BYTES = 24
TYPE_DECLARED, TYPE_CLOSED, TYPE_CHECKABLE = 1, 2, 4
FUNCTION_CLOSED = 4
FUNCTION_ACTIVATION = 8
OPEN_COMPONENTS, OPEN_FUNCTIONS, PACKAGE_LAYOUT = 1, 2, 4
WRAP = 150
REFERENCE_KINDS = ("component_id", "component_list", "child_list")
LOCATION_DEPTH = 8
LOCATION_KEYS = 256
ANY_INDEX = None
PATTERN_BYTES = 128
WEIGHT_SLOT = 7
SLOT_NONE = 255
FIRST_RESERVED_SLOT = 248
VALUE_CAP = 255
EXTENSION_PIECE = 100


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


def widened(kind):
    return ("dynamic_value", None) if kind[0] == "binding" else kind


def branch_kind(branches, document):
    kinds = [widened(classify(branch, document)) for branch in branches]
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
    kind = TYPE_KINDS.get(schema["type"]) if isinstance(schema.get("type"), str) else None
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


def reference_paths(schema, document, depth):
    schema = local(schema, document)
    if not isinstance(schema, dict) or depth > LOCATION_DEPTH:
        return []
    kind = common_kind(schema)
    if kind == "component_id":
        return [[]]
    if kind == "child_list":
        return [[ANY_INDEX], ["componentId"]]
    paths = []
    for key in ("oneOf", "anyOf", "allOf"):
        for branch in schema.get(key) or [] if isinstance(schema.get(key), list) else []:
            paths.extend(reference_paths(branch, document, depth + 1))
    if isinstance(schema.get("items"), dict):
        paths.extend([ANY_INDEX] + path for path in reference_paths(schema["items"], document, depth + 1))
    for name, value in (schema.get("properties") or {}).items() if isinstance(schema.get("properties"), dict) else []:
        paths.extend([name] + path for path in reference_paths(value, document, depth + 1))
    return [path for index, path in enumerate(paths) if path not in paths[:index]]


def pattern_of(segments):
    for segment in segments:
        if segment is not ANY_INDEX and (not segment or any(char in segment for char in "/~*")):
            raise ValueError(f"a Child-typed location has a segment the pointer patterns cannot hold: {segment!r}")
    pattern = "/".join("*" if segment is ANY_INDEX else segment for segment in segments)
    if len(pattern.encode("utf-8")) > PATTERN_BYTES:
        raise ValueError(f"a Child-typed location's pattern is longer than {PATTERN_BYTES} bytes: {pattern!r}")
    return pattern


def property_schemas(schema, document, skip):
    schemas = {}
    for part in object_parts(schema, document):
        if isinstance(part.get("properties"), dict):
            schemas.update((name, value) for name, value in part["properties"].items() if name not in skip)
    return schemas


def child_locations(schema, document, rows):
    locations = []
    for name, value in property_schemas(schema, document, ENVELOPE).items():
        key = next(index for index, row in enumerate(rows) if row[0] == name)
        if key >= LOCATION_KEYS:
            raise ValueError(f"a Child-typed location is on property {key}, past the {LOCATION_KEYS} a location can name")
        kind = classify(value, document)[0]
        paths = [[]] if kind in REFERENCE_KINDS else reference_paths(value, document, 0)
        kind = kind if kind in REFERENCE_KINDS else "component_id"
        locations.extend((pattern_of([name] + path), kind, key) for path in paths)
    return locations


def schema_slots(rows):
    if len(rows) > FIRST_RESERVED_SLOT:
        raise ValueError(f"more than {FIRST_RESERVED_SLOT} properties in one list: keys from {FIRST_RESERVED_SLOT} on are reserved "
                         "(records_accessibility_*, docs/records.md)")
    return list(range(len(rows)))


def layout_slots(name, rows, layout):
    listed = {item["name"]: item["slot"] for item in layout.get(name, [])}
    names = [row[0] for row in rows]
    unknown = [key for key in listed if key not in names]
    if unknown:
        raise ValueError(f"the package layout gives {name} properties its schema does not declare: {unknown}")
    return [listed.get(row_name, WEIGHT_SLOT if row_name == "weight" else SLOT_NONE) for row_name in names]


def is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value)


def tightest(found, plain, exclusive, lower):
    candidates = [(found[key], key == exclusive) for key in (plain, exclusive) if key in found]
    if not candidates:
        return None
    if lower:
        return max(candidates)
    return min(candidates, key=lambda candidate: (candidate[0], not candidate[1]))


def bound_of(schema, document):
    found = {}
    for part in object_parts(schema, document) if isinstance(local(schema, document), dict) else []:
        found.update((key, float(part[key])) for key in ("minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum") if is_number(part.get(key)))
    low = tightest(found, "minimum", "exclusiveMinimum", True)
    high = tightest(found, "maximum", "exclusiveMaximum", False)
    if low is None and high is None:
        return None
    flags = (BOUND_MINIMUM if low else 0) | (BOUND_EXCLUSIVE_MINIMUM if low and low[1] else 0)
    flags |= (BOUND_MAXIMUM if high else 0) | (BOUND_EXCLUSIVE_MAXIMUM if high and high[1] else 0)
    return flags, low[0] if low else 0.0, high[0] if high else 0.0


def member_schema(schema, kind, document):
    schema = local(schema, document) if isinstance(schema, dict) else {}
    if kind == "array" and isinstance(schema.get("items"), dict) and classify(schema["items"], document)[0] == "object":
        return local(schema["items"], document)
    return schema if kind == "object" else None


def member_rows(schema, document):
    rows, _, closed = object_table(schema, document, set())
    schemas = property_schemas(schema, document, set())
    return closed, [(name, kind, values, required, schemas.get(name, {})) for name, kind, values, required in rows]


def is_constrained(shape, document):
    closed, rows = shape
    return closed or any(required or bound_of(value, document) for _, _, _, required, value in rows)


def object_shape(schema, kind, document, where):
    target = member_schema(schema, kind, document)
    if target is None:
        return None
    closed, rows = member_rows(target, document)
    if len(rows) > VALUE_CAP:
        raise ValueError(f"{where} has more than {VALUE_CAP} members")
    for name, inner, _, _, value in rows:
        deeper = member_schema(value, inner, document)
        if deeper is not None and is_constrained(member_rows(deeper, document), document):
            raise ValueError(f"{where}.{name}: an object schema below a property's members is not checked (JUI checks one level)")
    members = [(name, inner, values, required, bound_of(value, document)) for name, inner, values, required, value in rows]
    return (closed, members) if rows or closed else None


def property_constraints(schema, document, rows, where):
    schemas = property_schemas(schema, document, ENVELOPE)
    shapes = [object_shape(schemas.get(name, {}), kind, document, f"{where}.{name}") for name, kind, _, _ in rows]
    return shapes, [bound_of(schemas.get(name, {}), document) for name, *_ in rows]


def component_entry(name, schema, document, layout=None):
    if not isinstance(schema, dict):
        return {"name": name, "flags": 0, "properties": [], "slots": [], "parents": [], "children": [], "locations": []}
    rows, declared, closed = object_table(schema, document, ENVELOPE)
    shapes, bounds = property_constraints(schema, document, rows, name)
    flags = (TYPE_DECLARED if declared else 0) | (TYPE_CLOSED if closed else 0) | (TYPE_CHECKABLE if is_checkable(schema, document) else 0)
    slots = schema_slots(rows) if layout is None else layout_slots(name, rows, layout)
    metadata = schema.get("metadata")
    return {"name": name, "flags": flags, "properties": rows, "slots": slots, "parents": names_of(schema, "allowedParents"),
            "children": names_of(schema, "allowedChildren"), "locations": child_locations(schema, document, rows),
            "metadata": minified(metadata) if isinstance(metadata, dict) else None, "shapes": shapes, "bounds": bounds}


def declared_properties(schema, document):
    found = {}
    for part in object_parts(schema, document):
        if isinstance(part.get("properties"), dict):
            found.update({name: local(value, document) for name, value in part["properties"].items()})
    return {name: value if isinstance(value, dict) else {} for name, value in found.items()}


def member_defaults(schema, document, argument):
    found = {}
    for name, value in declared_properties(schema, document).items():
        if any("default" in inner for inner in declared_properties(value, document).values()):
            raise ValueError(f"argument {argument}: a default below an argument's members is not applied (JUI fills one level)")
        if "default" in value:
            found[name] = value["default"]
    return found


def minified(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=False)


def argument_defaults(arguments, document, rows):
    declared = declared_properties(arguments, document) if isinstance(arguments, dict) else {}
    found = []
    for name, *_ in rows:
        schema = declared.get(name, {})
        members = member_defaults(schema, document, name)
        value = schema.get("default")
        if isinstance(value, dict):
            value = {**members, **value}
        found.append((minified(value) if "default" in schema else None, [(key, minified(item)) for key, item in members.items()]))
    return found


def function_entry(name, schema, document):
    schema = local(schema, document) if isinstance(schema, dict) else {}
    arguments = local((schema.get("properties") or {}).get("args") or {}, document)
    rows, _, closed = object_table(arguments, document, set()) if isinstance(arguments, dict) else ([], False, False)
    callers = CALLERS.get(schema.get("allowedCallers"), CALLERS["rendererOnly"])
    returns = RETURN_KINDS.get(schema.get("returnType"), "any")
    activation = FUNCTION_ACTIVATION if schema.get("requiresUserActivation") is True else 0
    return {"name": name, "flags": callers | (FUNCTION_CLOSED if closed else 0) | activation, "returns": returns, "arguments": rows,
            "slots": schema_slots(rows), "defaults": argument_defaults(arguments, document, rows)}


def normalize_version(version):
    text = str(version) if version is not None else ""
    return text[1:] if text.startswith("v") else text


def catalog_hash(data):
    return int.from_bytes(hashlib.sha256(data).digest()[:8], "big")


def package_slots(document, layout):
    if layout is None:
        return None
    names = [item["name"] for item in layout["components"]]
    if layout.get("catalogId") != document.get("catalogId") or names != list((document.get("components") or {}).keys()):
        raise ValueError("the package layout is not that of this catalog: another catalogId or other components")
    return {item["name"]: item["properties"] for item in layout["components"]}


class CatalogError(ValueError):
    pass


def is_identifier(name):
    return isinstance(name, str) and name.isidentifier()


def references(value):
    found, pending = [], [value]
    while pending:
        item = pending.pop()
        if isinstance(item, dict):
            found.extend(item["$ref"] for key in ("$ref",) if isinstance(item.get(key), str))
            pending.extend(item.values())
        elif isinstance(item, list):
            pending.extend(item)
    return found


def is_external(reference):
    return not reference.startswith("#") and not reference.startswith(COMMON_TYPES + "#")


def resolves(reference, document):
    if not reference.startswith("#"):
        return reference.startswith(COMMON_TYPES + "#/$defs/")
    target = document
    for part in reference[2:].split("/") if reference != "#" else []:
        part = part.replace("~1", "/").replace("~0", "~")
        target = target.get(part) if isinstance(target, dict) else None
    return target is not None


def is_self_contained(document):
    return all(resolves(reference, document) for reference in references(document))


def check_extensions(metadata, where):
    if metadata is None:
        return
    if not isinstance(metadata, dict) or any(key != "extensions" for key in metadata):
        raise CatalogError(f"Unrecognized {where} metadata field: only extensions is allowed")
    extensions = metadata.get("extensions", {})
    if not isinstance(extensions, dict) or not all(is_identifier(key) for key in extensions):
        raise CatalogError(f"Invalid UAX #31 extension key in the {where} metadata")


def check_component(name, schema, document):
    if not is_identifier(name):
        raise CatalogError(f"Invalid UAX #31 component identifier: {name!r}")
    schema = schema if isinstance(schema, dict) else {}
    for part in object_parts(schema, document):
        for key in part.get("properties") or {} if isinstance(part.get("properties"), dict) else {}:
            if key not in STANDARD_MIXINS and not is_identifier(key):
                raise CatalogError(f"Invalid UAX #31 property identifier: {name}.{key}")
    check_extensions(schema.get("metadata"), f"{name} component")


def check_function(name, schema, document):
    if not is_identifier(name):
        raise CatalogError(f"Invalid UAX #31 function identifier: {name!r}")
    schema = local(schema, document) if isinstance(schema, dict) else {}
    if schema.get("requiresUserActivation") is True and schema.get("allowedCallers", "rendererOnly") != "rendererOnly":
        raise CatalogError(f"requiresUserActivation needs allowedCallers rendererOnly: {name}")
    arguments = local((schema.get("properties") or {}).get("args") or {}, document)
    for part in object_parts(arguments, document) if isinstance(arguments, dict) else []:
        for key in part.get("properties") or {} if isinstance(part.get("properties"), dict) else {}:
            if not is_identifier(key):
                raise CatalogError(f"Invalid UAX #31 argument identifier: {name}.{key}")


def check_catalog(document, catalog_id=None, version=None):
    if not isinstance(document, dict) or not (catalog_id or document.get("catalogId")):
        raise CatalogError("catalog_id must be provided or exist in catalog schema")
    if normalize_version(version or document.get("protocolVersion") or "1.0") != "1.0":
        return
    external = [reference for reference in references(document) if is_external(reference)]
    if external:
        raise CatalogError(f"Unsupported external $ref: {external[0]}")
    check_extensions(document.get("metadata"), "catalog")
    for name, schema in (document.get("components") or {}).items() if isinstance(document.get("components"), dict) else []:
        check_component(name, schema, document)
    for name, schema in (document.get("functions") or {}).items() if isinstance(document.get("functions"), dict) else []:
        check_function(name, schema, document)


def union_names(document, union):
    branches = ((document.get("$defs") or {}).get(union) or {}).get("oneOf") if isinstance(document.get("$defs"), dict) else None
    if not isinstance(branches, list):
        return None
    return {reference.rsplit("/", 1)[1] for reference in references(branches) if reference.startswith("#/")}


def listed(entries, names):
    if not isinstance(entries, dict) or names is None:
        return entries
    return {name: schema for name, schema in entries.items() if name in names}


def catalog_tables(document, catalog_id=None, version=None, digest=0, layout=None):
    check_catalog(document, catalog_id, version)
    components = listed(document.get("components"), union_names(document, "anyComponent"))
    functions = listed(document.get("functions"), union_names(document, "anyFunction"))
    slots = package_slots(document, layout)
    if isinstance(components, list):
        types = [component_entry(item if isinstance(item, str) else item.get("name"), None, document) for item in components]
    else:
        types = [component_entry(name, schema, document, slots) for name, schema in (components or {}).items()]
    calls = [function_entry(name, schema, document) for name, schema in (functions or {}).items()] if isinstance(functions, dict) else []
    flags = (OPEN_COMPONENTS if components is None else 0) | (OPEN_FUNCTIONS if functions is None else 0) | (PACKAGE_LAYOUT if layout else 0)
    return {"id": catalog_id or document.get("catalogId"), "version": normalize_version(version or document.get("protocolVersion") or "1.0"),
            "types": types, "functions": calls, "flags": flags, "hash": digest, "hints": size_hints(layout)}


def size_hints(layout):
    hints = [item.get("sizeHint") or {} for item in (layout or {}).get("components") or []]
    pairs = [(hint.get("width", 0), hint.get("height", 0)) for hint in hints]
    if any(not isinstance(value, int) or isinstance(value, bool) or not 0 <= value <= 0xFFFF for pair in pairs for value in pair):
        raise ValueError("a juiSizeHint width or height is not a whole number of dp from 0 to 65535")
    return [value for pair in pairs for value in pair] if any(any(pair) for pair in pairs) else []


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
            for item in items:
                offset = self.text(item)
                if offset >= NAME_BASIC_BIT:
                    raise ValueError("the catalog's strings pass 32 KiB")
                self.names.append(offset)
        return self.lists[key]

    def mixed_name_list(self, basic_first, basic_count, extra):
        key = (None, basic_first, basic_count, tuple(extra))
        if key not in self.lists:
            self.lists[key] = len(self.names)
            self.names.extend([NAME_BASIC_BIT | basic_first, basic_count])
            for item in extra:
                offset = self.text(item)
                if offset >= NAME_BASIC_BIT:
                    raise ValueError("the catalog's strings pass 32 KiB")
                self.names.append(offset)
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


def shared_prefix(key, shared_names):
    if not shared_names or len(key) < 4:
        return None
    for length in range(len(key) - 1, 2, -1):
        prefix = key[:length]
        if prefix in shared_names:
            return shared_names[prefix], length, key[length:]
    return None


def property_rows(rows, slots, pool, links=None, shared_names=None):
    out = []
    for index, ((name, kind, values, required), slot) in enumerate(zip(rows, slots)):
        if len(values or []) > VALUE_CAP:
            raise ValueError(f"property {name} has more than {VALUE_CAP} enum values")
        flags = PROPERTY_REQUIRED if required else 0
        key = tuple(values or [])
        prefix = None if (links and index in links) or (shared_names and len(key) >= 2 and key in shared_names) else shared_prefix(key, shared_names)
        if links and index in links:
            first, count, extra = links[index]
        elif shared_names and len(key) >= 2 and key in shared_names:
            first, count, extra = shared_names[key], len(key), PROPERTY_BASIC_NAMES
        elif prefix is not None:
            basic_first, basic_count, tail = prefix
            first, count, extra = pool.mixed_name_list(basic_first, basic_count, tail), len(key), 0
        else:
            first, count, extra = pool.name_list(values or []), len(values or []), 0
        out.append(f"{{{pool.text(name)}, catalog_kind_{kind}, {flags | extra}, {first}, {count}, {slot}}}")
    return out


def default_offset(pool, text):
    offset = 0 if text is None else pool.text(text) + 1
    if offset > 0xFFFF:
        raise ValueError("the catalog's strings pass 64 KiB")
    return offset


def function_rows(tables, pool, properties, defaults):
    functions, member_rows = [], []
    after = len(properties) + sum(len(entry["arguments"]) for entry in tables["functions"])
    for entry in tables["functions"]:
        first, links = len(properties), {}
        for index, (text, members) in enumerate(entry.get("defaults") or []):
            defaults.append(default_offset(pool, text))
            if members:
                links[index] = (after + len(member_rows), len(members), 0)
                member_rows.extend(members)
        properties.extend(property_rows(entry["arguments"], entry["slots"], pool, links))
        defaults.extend([0] * (len(properties) - len(defaults)))
        functions.append(f"{{{pool.text(entry['name'])}, catalog_kind_{entry['returns']}, {entry['flags']}, {first}, {len(entry['arguments'])}}}")
    for name, text in member_rows:
        properties.append(f"{{{pool.text(name)}, catalog_kind_any, 0, 0, 0, {SLOT_NONE}}}")
        defaults.append(default_offset(pool, text))
    return functions


def bound_row(row, bound):
    flags, minimum, maximum = bound
    return f"{{{row}, {flags}, {minimum!r}, {maximum!r}}}"


def type_members(entry, pool, properties, bounds, shared_names=None):
    first = len(properties)
    after = first + len(entry["properties"])
    links, members = {}, []
    for index, shape in enumerate(entry.get("shapes") or []):
        if shape is not None:
            links[index] = (after + len(members), len(shape[1]), PROPERTY_MEMBERS | (PROPERTY_CLOSED if shape[0] else 0))
            members.extend(shape[1])
    properties.extend(property_rows(entry["properties"], entry["slots"], pool, links, shared_names))
    properties.extend(property_rows([member[:4] for member in members], [SLOT_NONE] * len(members), pool, None, shared_names))
    limits = list(entry.get("bounds") or []) + [member[4] for member in members]
    bounds.extend(bound_row(first + index, bound) for index, bound in enumerate(limits) if bound is not None)


def table_rows(tables, pool, locations, bounds, shared_names=None):
    properties, types, functions = [], [], []
    for entry in tables["types"]:
        first, place = len(properties), len(locations)
        type_members(entry, pool, properties, bounds, shared_names)
        locations.extend(f"{{{pool.text(pattern)}, catalog_kind_{kind}, {key}}}" for pattern, kind, key in entry["locations"])
        parents, children = pool.name_list(entry["parents"]), pool.name_list(entry["children"])
        types.append(f"{{{pool.text(entry['name'])}, {entry['flags']}, {first}, {len(entry['properties'])}, {parents}, "
                     f"{len(entry['parents'])}, {children}, {len(entry['children'])}, {place}, {len(entry['locations'])}}}")
    defaults = [0] * len(properties)
    functions = function_rows(tables, pool, properties, defaults)
    return properties, types, functions, defaults if any(defaults) else []


def type_metadata(tables, pool):
    offsets = [default_offset(pool, entry.get("metadata")) for entry in tables["types"]]
    return offsets if any(offsets) else []


def array(lines, storage, ctype, name, rows):
    if not rows:
        return "NULL"
    lines.extend(wrapped(f"{storage}const {ctype} {name}[] = {{", rows, "};"))
    return name


def emit_catalog(tables, symbol, storage="static ", public="", definition="NULL", shared_names=None):
    pool = Pool()
    locations, bounds = [], []
    properties, types, functions, defaults = table_rows(tables, pool, locations, bounds, shared_names)
    lines = []
    names = array(lines, storage, "uint16_t", f"{symbol}_names", [str(offset) for offset in pool.names])
    type_table = array(lines, storage, "CatalogType", f"{symbol}_types", types)
    property_table = array(lines, storage, "CatalogProperty", f"{symbol}_properties", properties)
    function_table = array(lines, storage, "CatalogFunction", f"{symbol}_functions", functions)
    location_table = array(lines, storage, "CatalogLocation", f"{symbol}_locations", locations)
    hint_table = array(lines, storage, "uint16_t", f"{symbol}_size_hints", [str(value) for value in tables.get("hints") or []])
    default_table = array(lines, storage, "uint16_t", f"{symbol}_defaults", [str(value) for value in defaults])
    metadata_table = array(lines, storage, "uint16_t", f"{symbol}_type_metadata", [str(value) for value in type_metadata(tables, pool)])
    bound_table = array(lines, storage, "CatalogBound", f"{symbol}_bounds", bounds)
    strings = f"{symbol}_strings"
    lines.append(f"{storage}const char {strings}[] =")
    lines.extend(f"    {c_string(text)} \"\\000\"" for text in pool.texts)
    lines.append('    "";')
    fields = [c_string(tables["id"] or ""), c_string(tables["version"]), strings, names, type_table, property_table, function_table,
              str(len(tables["types"])), str(len(tables["functions"])), str(tables["flags"]), location_table,
              "0x%016xu" % tables.get("hash", 0), definition, hint_table, default_table, metadata_table, bound_table, str(len(bounds))]
    lines.extend(wrapped(f"{public}const ProtocolCatalog {symbol} = {{", fields, "};"))
    return lines, pool


def byte_count(tables, shared_names=None):
    _, pool = emit_catalog(tables, "measure", shared_names=shared_names)
    locations, bounds = [], []
    properties, types, functions, defaults = table_rows(tables, Pool(), locations, bounds, shared_names)
    return {"strings": pool.size + 1, "names": 2 * len(pool.names), "types": 20 * len(types), "properties": 8 * len(properties),
            "functions": 8 * len(functions), "locations": 4 * len(locations),
            "defaults": 2 * len(defaults), "metadata": 2 * len(type_metadata(tables, Pool())),
            "bounds": BOUND_BYTES * len(bounds)}


def basic_extensions():
    return json.loads((pathlib.Path(__file__).parent / "basic_extensions.json").read_text())


def basic_functions():
    return json.loads((pathlib.Path(__file__).parent / "basic_functions.json").read_text())


def extension_listing(symbol):
    names = {name: list(properties) for name, properties in basic_extensions().items()}
    names["functions"] = list(basic_functions())
    text = json.dumps(names, separators=(",", ":"))
    pieces = [c_string(text[start:start + EXTENSION_PIECE]) for start in range(0, len(text), EXTENSION_PIECE)]
    return [f"const char {symbol}_extensions[] ="] + [f"    {piece}" for piece in pieces[:-1]] + [f"    {pieces[-1]};"]


def extend(document):
    for name, properties in basic_extensions().items():
        parts = document["components"][name].get("allOf", [document["components"][name]])
        target = next(part for part in parts if "properties" in part and "component" in part["properties"])
        target["properties"].update(properties)
    functions = basic_functions()
    if functions.keys() & document["functions"].keys():
        raise CatalogError("a function of basic_functions.json is one of the Basic catalog now")
    document["functions"].update(functions)
    document["$defs"]["anyFunction"]["oneOf"].extend({"$ref": f"#/functions/{name}"} for name in functions)
    return document


def basic_enum_slices():
    source = (pathlib.Path(__file__).resolve().parents[2] / "protocol" / "catalogs" / "basic.c").read_text()
    names = [int(value) for value in re.findall(r"\d+", re.search(r"protocol_catalog_basic_names\[\] = \{(.*?)\};", source, re.S).group(1))]
    strings_block = re.search(r"protocol_catalog_basic_strings\[\] =\s*(.*?);", source, re.S).group(1)
    blob = "".join(bytes(part, "ascii").decode("unicode_escape") for part in re.findall(r'"((?:\\.|[^"])*)"', strings_block))
    slices = {}
    for kind, first, count in re.findall(r"\{\d+, catalog_kind_(enum|dynamic_enum), \d+, (\d+), (\d+), \d+\}", source):
        first, count = int(first), int(count)
        if count >= 2:
            values = tuple(blob[names[index]:blob.index("\0", names[index])] for index in range(first, first + count))
            slices.setdefault(values, first)
    return slices


def main():
    if len(sys.argv) not in (3, 4, 5):
        sys.exit("usage: gen.py SCHEMA OUT [SYMBOL [LAYOUT]]")
    data = pathlib.Path(sys.argv[1]).read_bytes()
    symbol = sys.argv[3] if len(sys.argv) >= 4 else "basic"
    try:
        layout = json.loads(pathlib.Path(sys.argv[4]).read_bytes()) if len(sys.argv) == 5 else None
        document = extend(json.loads(data)) if symbol == "basic" else json.loads(data)
        tables = catalog_tables(document, digest=catalog_hash(data), layout=layout)
    except (ValueError, KeyError, TypeError, OSError) as error:
        sys.exit(f"gen.py: {error}")
    shared_names = None if symbol == "basic" else basic_enum_slices()
    lines, _ = emit_catalog(tables, f"protocol_catalog_{symbol}", "static ", "", shared_names=shared_names)
    if symbol == "basic":
        place = next(index for index, line in enumerate(lines) if line.startswith("const ProtocolCatalog "))
        lines[place:place] = extension_listing(f"protocol_catalog_{symbol}")
    header = ["#include <stddef.h>", "", '#include "protocol/catalogs/catalogs.h"', ""]
    pathlib.Path(sys.argv[2]).write_text("\n".join(header + lines) + "\n")
    sizes = byte_count(tables, shared_names=shared_names)
    print(f"{sys.argv[2]}: {len(tables['types'])} components, {len(tables['functions'])} functions, "
          f"hash {tables['hash']:016x}, {sum(sizes.values())} bytes of tables ({', '.join(f'{key} {value}' for key, value in sizes.items())})")


if __name__ == "__main__":
    main()
