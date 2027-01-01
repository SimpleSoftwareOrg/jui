# tools/catalog/gen.jq: the validation tables of an A2UI catalog's JSON Schema, for tools/catalog/gen.sh (its head says what the tables hold) and the
# conformance suites' own catalogs. catalog_tables makes the tables from a document, emit writes them as C. An error that is an object
# {"catalog": TEXT} is a load rule of A2UI v1.0 that the document breaks; any other is a limit of JUI's tables.

def kinds: ["any", "string", "number", "boolean", "dynamic_string", "dynamic_number", "dynamic_boolean", "dynamic_string_list", "dynamic_value",
  "component_id", "component_list", "child_list", "action", "enum", "dynamic_enum", "object", "array", "void", "validation", "binding"];
def common_kinds: {DynamicString: "dynamic_string", DynamicNumber: "dynamic_number", DynamicBoolean: "dynamic_boolean", DynamicStringList: "dynamic_string_list",
  DynamicValue: "dynamic_value", DataBinding: "binding", FunctionCall: "dynamic_value", ComponentId: "component_id", Child: "component_id", ChildList: "child_list", Action: "action"};
def type_kinds: {string: "string", number: "number", integer: "number", boolean: "boolean", object: "object", array: "array"};
def return_kinds: {string: "string", number: "number", boolean: "boolean", array: "array", object: "object", void: "void", validationResult: "validation", any: "any"};
def callers: {rendererOnly: 1, agentOnly: 2, rendererOrAgent: 3};
def mixins: ["@catalogId", "@accessibility", "@metadata", "@checks"];
def envelope: ["id", "component"] + mixins;
def slot_none: 255;
def weight_slot: 7;
def first_reserved_slot: 248; # records_accessibility_*, docs/records.md
def value_cap: 255;
def basic_bit: 32768;

def flag($bit): if . then $bit else 0 end;
def distinct: reduce .[] as $item ([]; if any(.[]; . == $item) then . else . + [$item] end);
def value_text: # as the tables have always written it
  if type == "string" then . elif . == null then "None" elif . == true then "True" elif . == false then "False" else tojson end;
def must_not($found; text): if $found == [] then . else $found[0] | error(text) end; # the text is made of the first one found
def last_part: split("/") | last;
def truthy: . != null and . != false and . != "" and . != 0 and . != [] and . != {};

# --- reading a schema

def local($document):
  def step($seen):
    if type == "object" and (."$ref" | type) == "string" and (."$ref" | startswith("#/")) and $seen < 16 then
      . as $schema
      | (reduce (."$ref"[2:] | split("/")[]) as $part ($document; if type == "object" then .[$part] else null end)) as $target
      | if ($target | type) == "object" then $target + ($schema | del(."$ref")) | step($seen + 1) else . end
    else . end;
  step(0);

def common_kind:
  if type == "object" and (."$ref" | type) == "string" and (."$ref" | contains("#/$defs/")) then common_kinds[."$ref" | last_part] else null end;

def enum_of: if (.enum | type) == "array" then .enum | must_not(map(select(type == "array" or type == "object")); "an enum value is an object or a list: \(tojson)") | map(value_text) elif has("const") then must_not([.const | arrays, objects]; "a const is an object or a list: \(tojson)") | [.const | value_text] else null end;

def classify($document): # [kind, enum values or null]
  def branches:
    map(classify($document) | if .[0] == "binding" then ["dynamic_value", null] else . end)
    | (map(select(.[0] == "enum")[1]) | first) as $values
    | if $values != null and all(.[]; .[0] | IN("enum", "dynamic_value", "object")) then ["dynamic_enum", $values]
      elif (map(.[0]) | unique | length) == 1 then .[0]
      else ["any", null] end;
  local($document)
  | if type != "object" or . == {} then ["any", null]
    else common_kind as $common | enum_of as $values
    | if $common != null then [$common, null]
      elif $values != null then ["enum", $values]
      elif (.oneOf | type) == "array" and .oneOf != [] then .oneOf | branches
      elif (.anyOf | type) == "array" and .anyOf != [] then .anyOf | branches
      elif (.allOf | type) == "array" and .allOf != [] then .allOf[0] | classify($document)
      elif .type == "array" then
        if (.items | type) == "object" and (.items | local($document) | common_kind) == "component_id" then ["component_list", null] else ["array", null] end
      else [(.type | strings | type_kinds[.]) // "any", null] end
    end;

def list_at($key; $kind): .[$key] // [] | if type == "array" and all(.[]; type == $kind) then .[] else error("\($key) is not a list of \($kind)s: \(tojson)") end;
def object_parts($document): local($document) | ., (list_at("allOf"; "object") | object_parts($document));

def property_schemas($document; $skip):
  reduce (object_parts($document).properties | objects | to_entries[] | select(.key | IN($skip[]) | not)) as $entry ({}; .[$entry.key] = $entry.value);

def object_table($document; $skip): # rows: [name, kind, enum values, required]
  [object_parts($document)] as $parts
  | (property_schemas($document; $skip) | map_values(classify($document))) as $properties
  | ([$parts[] | list_at("required"; "string") | select(IN($skip[]) | not)] | distinct) as $required
  | {rows: ([$properties | to_entries[] | [.key, .value[0], .value[1], (.key | IN($required[]))]]
       + [$required[] | select(in($properties) | not) | [., "any", null, true]]),
     declared: any($parts[]; (.properties | type) == "object"),
     closed: any($parts[]; .additionalProperties == false or .unevaluatedProperties == false)};

def is_checkable($document):
  any(object_parts($document).properties | objects; has("@checks") or has("checks"))
  or any(list_at("allOf"; "object") | ."$ref" // ""; endswith("/Checkable"));

def names_of($key): if (.[$key] | type) == "array" then [.[$key][] | strings] else [] end;

# --- Child-typed locations: null stands for an array index

def reference_paths($document; $depth):
  local($document)
  | if type != "object" or $depth > 8 then []
    else common_kind as $kind
    | if $kind == "component_id" then [[]]
      elif $kind == "child_list" then [[null], ["componentId"]]
      else [((.oneOf, .anyOf, .allOf) | arrays[] | reference_paths($document; $depth + 1)[]),
            (.items | objects | [null] + reference_paths($document; $depth + 1)[]),
            (.properties | objects | to_entries[] | [.key] + (.value | reference_paths($document; $depth + 1)[]))] | distinct
      end
    end;

def pattern_of:
  must_not([.[] | strings | select(. == "" or test("[/~*]"))]; "a Child-typed location has a segment the pointer patterns cannot hold: \(.)")
  | map(. // "*") | join("/") | if utf8bytelength > 128 then error("a Child-typed location's pattern is longer than 128 bytes: \(.)") else . end;

def child_locations($document; $rows): # [pattern, kind, place of the property]
  [property_schemas($document; envelope) | to_entries[] | . as {key: $name, value: $value}
   | ($rows | map(.[0]) | index([$name])) as $key
   | if $key >= 256 then error("a Child-typed location is on property \($key), past the 256 a location can name") else . end
   | ($value | classify($document)[0]) as $kind
   | ($kind | IN("component_id", "component_list", "child_list")) as $whole
   | (if $whole then [] else $value | reference_paths($document; 0)[] end)
   | [([$name] + . | pattern_of), (if $whole then $kind else "component_id" end), $key]];

# --- slots, bounds, members

def schema_slots: # of rows
  if length > first_reserved_slot then error("more than \(first_reserved_slot) properties in one list: keys from \(first_reserved_slot) on are reserved") else [range(length)] end;

def layout_slots($name; $layout):
  ([($layout[$name] // [])[] | {(.name): .slot}] | add // {}) as $listed
  | map(.[0]) as $names
  | (($listed | keys_unsorted) - $names) as $unknown
  | if $unknown != [] then error("the package layout gives \($name) properties its schema does not declare: \($unknown | tojson)") else . end
  | $names | map($listed[.] // (if . == "weight" then weight_slot else slot_none end));

def bound_of($document): # [flags, minimum, maximum] or null
  if (local($document) | type) != "object" then null else
    (reduce object_parts($document) as $part ({}; . + ($part | with_entries(select((.key | IN("minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum")) and (.value | type) == "number") | .value += 0)))) as $found
    | ([($found.minimum | numbers | [., false]), ($found.exclusiveMinimum | numbers | [., true])] | max) as $low
    | ([($found.maximum | numbers | [., 1]), ($found.exclusiveMaximum | numbers | [., 0])] | min) as $high
    | if $low == null and $high == null then null
      else [($low != null | flag(1)) + ($low != null and $low[1] | flag(4)) + ($high != null | flag(2)) + ($high != null and $high[1] == 0 | flag(8)), ($low[0] // 0), ($high[0] // 0)] end
  end;

def member_schema($kind; $document):
  (if type == "object" then local($document) else {} end)
  | if $kind == "array" and (.items | type) == "object" and (.items | classify($document)[0]) == "object" then .items | local($document)
    elif $kind == "object" then .
    else null end;

def object_shape($kind; $document; $where): # {closed, members: [name, kind, enum values, required, bound]} or null
  def members: property_schemas($document; []) as $schemas | object_table($document; []) | {closed, rows: [.rows[] | . + [$schemas[.[0]] // {}]]};
  member_schema($kind; $document)
  | if . == null then null else
      members
      | if (.rows | length) > value_cap then error("\($where) has more than \(value_cap) members") else . end
      | must_not([.rows[] | . as $row | .[4] | member_schema($row[1]; $document) | values | members
                  | select(.closed or any(.rows[]; .[3] or (.[4] | bound_of($document)) != null)) | $row[0]];
          "\($where).\(.): an object schema below a property's members is not checked (JUI checks one level)")
      | if .rows == [] and (.closed | not) then null else {closed, members: [.rows[] | .[:4] + [.[4] | bound_of($document)]]} end
    end;

def component_entry($name; $document; $layout):
  if type != "object" then {name: $name, flags: 0, properties: [], slots: [], parents: [], children: [], locations: [], metadata: null, shapes: [], bounds: []}
  else
    object_table($document; envelope) as {$rows, $declared, $closed}
    | property_schemas($document; envelope) as $schemas
    | {name: $name,
       flags: (($declared | flag(1)) + ($closed | flag(2)) + (is_checkable($document) | flag(4))),
       properties: $rows,
       slots: ($rows | if $layout == null then schema_slots else layout_slots($name; $layout) end),
       parents: names_of("allowedParents"),
       children: names_of("allowedChildren"),
       locations: child_locations($document; $rows),
       metadata: (.metadata | if type == "object" then tojson else null end),
       shapes: [$rows[] | . as $row | $schemas[$row[0]] // {} | object_shape($row[1]; $document; "\($name).\($row[0])")],
       bounds: [$rows[] | $schemas[.[0]] // {} | bound_of($document)]}
  end;

# --- functions

def declared_properties($document): property_schemas($document; []) | map_values(local($document) | if type == "object" then . else {} end);

def member_defaults($document; $argument):
  declared_properties($document)
  | must_not([.[] | declared_properties($document)[] | select(has("default"))]; "argument \($argument): a default below an argument's members is not applied (JUI fills one level)")
  | with_entries(select(.value | has("default")) | .value |= .default);

def argument_defaults($document; $rows): # for each argument [its default as JSON or null, [[member, its default as JSON]...]]
  (if type == "object" then declared_properties($document) else {} end) as $declared
  | [$rows[] | .[0] as $name | ($declared[$name] // {}) | member_defaults($document; $name) as $members
     | [(if has("default") then .default | (if type == "object" then $members + . else . end) | tojson else null end), [$members | to_entries[] | [.key, (.value | tojson)]]]];

def arguments_of($document): (.properties // {}).args // {} | local($document);

def word($key): .[$key] | if . == null then empty elif type == "string" then . else error("\($key) is not a text: \(tojson)") end;

def function_entry($name; $document):
  (if type == "object" then local($document) else {} end)
  | arguments_of($document) as $arguments
  | (if ($arguments | type) == "object" then $arguments | object_table($document; []) else {rows: [], closed: false} end) as {$rows, $closed}
  | {name: $name,
     flags: ((callers[word("allowedCallers")] // 1) + ($closed | flag(4)) + (.requiresUserActivation == true | flag(8))),
     returns: (return_kinds[word("returnType")] // "any"),
     arguments: $rows,
     slots: ($rows | schema_slots),
     defaults: ($arguments | argument_defaults($document; $rows))};

# --- the load rules

def normalize_version: if . == null then "" else tostring | ltrimstr("v") end;
def refuse: {catalog: .} | error;
def is_identifier: type == "string" and test("\\A[\\p{XID_Start}_]\\p{XID_Continue}*\\z");
def references: .. | objects | ."$ref" | strings;
def is_external: (startswith("#") or startswith("common_types.json#")) | not;

def is_self_contained:
  . as $document
  | all(references;
      if startswith("#") | not then startswith("common_types.json#/$defs/")
      elif . == "#" then true
      else reduce (.[2:] | split("/")[] | gsub("~1"; "/") | gsub("~0"; "~")) as $part ($document; if type == "object" then .[$part] else null end) | . != null end);

def check_extensions($where):
  if . == null then . else
    (if type != "object" or any(keys_unsorted[]; . != "extensions") then "Unrecognized \($where) metadata field: only extensions is allowed" | refuse else . end)
    | (if has("extensions") then .extensions else {} end)
    | if type != "object" or any(keys_unsorted[]; is_identifier | not) then "Invalid UAX #31 extension key in the \($where) metadata" | refuse else . end
  end;

def check_component($name; $document):
  if $name | is_identifier | not then "Invalid UAX #31 component identifier: '\($name)'" | refuse else . end
  | (if type == "object" then . else {} end)
  | ([object_parts($document).properties | objects | keys_unsorted[] | select((IN(mixins[]) or is_identifier) | not)] | first // null) as $wrong
  | if $wrong != null then "Invalid UAX #31 property identifier: \($name).\($wrong)" | refuse else . end
  | .metadata | check_extensions("\($name) component");

def check_function($name; $document):
  if $name | is_identifier | not then "Invalid UAX #31 function identifier: '\($name)'" | refuse else . end
  | (if type == "object" then local($document) else {} end)
  | if .requiresUserActivation == true and has("allowedCallers") and .allowedCallers != "rendererOnly" then "requiresUserActivation needs allowedCallers rendererOnly: \($name)" | refuse else . end
  | arguments_of($document) | objects
  | ([object_parts($document).properties | objects | keys_unsorted[] | select(is_identifier | not)] | first // null) as $wrong
  | if $wrong != null then "Invalid UAX #31 argument identifier: \($name).\($wrong)" | refuse else . end;

def check_catalog($id; $version): # the document itself, or an error
  . as $document
  | if type != "object" or (($id | truthy) or (.catalogId | truthy) | not) then "catalog_id must be provided or exist in catalog schema" | refuse else . end
  | must_not([.catalogId, .protocolVersion | arrays, objects]; "catalogId or protocolVersion is not a text: \(tojson)")
  | if ([$version, .protocolVersion, "1.0"] | map(select(truthy)) | first | normalize_version) != "1.0" then . else
      ([references | select(is_external)] | first // null) as $external
      | if $external != null then "Unsupported external $ref: \($external)" | refuse else . end
      | [(.metadata | check_extensions("catalog")),
         (.components | objects | to_entries[] | .key as $name | .value | check_component($name; $document)),
         (.functions | objects | to_entries[] | .key as $name | .value | check_function($name; $document))] as $checked
      | $document
    end;

# --- the tables of a catalog

def union_names($union):
  (."$defs" | objects | .[$union] // {}) // {}
  | if type == "object" then . else "$defs.\($union) is not an object" | refuse end
  | if (.oneOf | type) == "array" then [.oneOf | references | select(startswith("#/")) | last_part] else null end;
def listed($names): if type != "object" or $names == null then . else with_entries(select(.key | IN($names[]))) end;

def size_hints:
  [((. // {}).components // [])[] | .sizeHint // {} | (.width // 0), (.height // 0)]
  | if any(.[]; type != "number" or . != floor or . < 0 or . > 65535) then error("a juiSizeHint width or height is not a whole number of dp from 0 to 65535") else . end
  | if any(.[]; . != 0) then . else [] end;

def package_slots($layout):
  if $layout == null then null
  elif $layout.catalogId != .catalogId or [$layout.components[].name] != ((.components // {}) | keys_unsorted) then error("the package layout is not that of this catalog: another catalogId or other components")
  else [$layout.components[] | {(.name): .properties}] | add // {} end;

def catalog_tables($id; $version; $digest; $layout): # $digest: the first 16 hexadecimal digits of the SHA-256
  . as $document | check_catalog($id; $version)
  | (.components | listed($document | union_names("anyComponent"))) as $components
  | (.functions | listed($document | union_names("anyFunction"))) as $functions
  | package_slots($layout) as $slots
  | {id: ([$id, .catalogId] | map(select(truthy)) | first),
     version: ([$version, .protocolVersion, "1.0"] | map(select(truthy)) | first | normalize_version),
     types: [if ($components | type) == "array" then $components[] | (if type == "string" then . else .name end) as $name | null | component_entry($name; $document; null)
             else ($components // {}) | to_entries[] | .key as $name | .value | component_entry($name; $document; $slots) end],
     functions: [$functions | objects | to_entries[] | .key as $name | .value | function_entry($name; $document)],
     flags: (($components == null | flag(1)) + ($functions == null | flag(2)) + (($layout | truthy) | flag(4))),
     hash: $digest,
     hints: ($layout | size_hints)};

# --- C

def octal: [. / 64, . / 8 % 8, . % 8] | map(floor | tostring) | add;
def c_string:
  [explode[]
   | if . == 34 or . == 92 then "\\" + ([.] | implode)
     elif . >= 32 and . < 127 and . != 63 then [.] | implode
     elif . < 128 then "\\" + octal
     elif . < 2048 then "\\" + ((192 + (. / 64 | floor), 128 + . % 64) | octal)
     elif . < 65536 then "\\" + ((224 + (. / 4096 | floor), 128 + (. / 64 | floor) % 64, 128 + . % 64) | octal)
     else "\\" + ((240 + (. / 262144 | floor), 128 + (. / 4096 | floor) % 64, 128 + (. / 64 | floor) % 64, 128 + . % 64) | octal) end]
  | "\"" + add + "\"";
def c_double: . + 0 | tostring | if test("^-?[0-9]+$") then . + ".0" else . end;

def wrapped($prefix; $suffix): # items to lines of at most 150 characters
  reduce .[] as $item ({lines: [], line: $prefix};
    if (.line | length) + ($item | length) + 2 > 150 then {lines: (.lines + [.line | sub(" +$"; "")]), line: "    "} else . end | .line += $item + ", ")
  | .lines + [(.line | sub(" +$"; "") | sub(",+$"; "")) + $suffix];

# A row is {uses, cells}: uses are what it puts into the strings and names, in that order; a cell is a text, or {text}, {after} (its offset plus one, 0
# for none), {list} or {mixed} for the number that the strings or names give it.
def list_use: if . == [] then empty else {list: .} end;

def property_rows($slots; $links; $shared): # of rows
  def prefix_of:
    . as $values | if length < 4 then null else first(range($values | length - 1; 2; -1) | . as $long | $shared[$values[:$long] | tojson] | values | {mixed: [., $long, $values[$long:]]}) // null end;
  [to_entries[] | .key as $index | .value as [$name, $kind, $given, $required] | ($given // []) as $values
   | if ($values | length) > value_cap then error("property \($name) has more than \(value_cap) enum values") else . end
   | (if ($values | length) >= 2 then $shared[$values | tojson] else null end) as $same
   | (if $links[$index | tostring] != null then $links[$index | tostring] | {uses: [], first: (.[0] | tostring), count: .[1], extra: .[2]}
      elif $same != null then {uses: [], first: ($same | tostring), count: ($values | length), extra: 8}
      else ($values | prefix_of) as $mixed
      | if $mixed != null then {uses: [$mixed], first: $mixed, count: ($values | length), extra: 0}
        else {uses: [$values | list_use], first: {list: $values}, count: ($values | length), extra: 0} end end) as $link
   | {uses: ($link.uses + [{text: $name}]), cells: [{text: $name}, "catalog_kind_\($kind)", (($required | flag(1)) + $link.extra | tostring), $link.first, ($link.count | tostring), ($slots[$index] | tostring)]}];

def shape_links($after): # the members of each shape stand one after another, from $after on
  reduce to_entries[] as $entry ({at: $after, links: {}, members: []};
    if $entry.value == null then . else
      .links[$entry.key | tostring] = [.at, ($entry.value.members | length), 4 + ($entry.value.closed | flag(2))]
      | .at += ($entry.value.members | length) | .members += $entry.value.members end);

def type_rows($shared): # of the types: {types, properties, locations, bounds, order}
  reduce .[] as $entry ({types: [], properties: [], locations: [], bounds: [], order: []};
    (.properties | length) as $first | (.locations | length) as $place
    | ($entry.shapes | shape_links($first + ($entry.properties | length))) as $shapes
    | (($entry.properties | property_rows($entry.slots; $shapes.links; $shared)) + ($shapes.members | map(.[:4]) | property_rows([range(length) | slot_none]; {}; $shared))) as $rows
    | [$entry.locations[] | {uses: [{text: .[0]}], cells: [{text: .[0]}, "catalog_kind_\(.[1])", (.[2] | tostring)]}] as $locations
    | {uses: [($entry.parents, $entry.children | list_use), {text: $entry.name}],
       cells: [{text: $entry.name}, ($entry.flags, $first, ($entry.properties | length) | tostring), {list: $entry.parents}, ($entry.parents | length | tostring),
               {list: $entry.children}, ($entry.children | length | tostring), ($place, ($locations | length) | tostring)]} as $type
    | .properties += $rows | .locations += $locations | .types += [$type] | .order += $rows + $locations + [$type]
    | .bounds += [$entry.bounds + ($shapes.members | map(.[4])) | to_entries[] | select(.value != null)
        | {uses: [], cells: [($first + .key, .value[0] | tostring), (.value[1], .value[2] | c_double)]}]);

def function_rows($before; $shared): # of the functions, whose arguments follow $before properties: {functions, properties, defaults, order}
  ($before + (map(.arguments | length) | add // 0)) as $after
  | reduce .[] as $entry ({functions: [], properties: [], defaults: [], members: [], order: []};
      ($before + (.properties | length)) as $first
      | (reduce ($entry.defaults | to_entries[] | select(.value[1] != [])) as $default ({at: ($after + (.members | length)), links: {}};
           .links[$default.key | tostring] = [.at, ($default.value[1] | length), 0] | .at += ($default.value[1] | length))).links as $links
      | [$entry.defaults[] | {after: .[0]}] as $defaults
      | ($entry.arguments | property_rows($entry.slots; $links; {})) as $rows
      | {uses: [{text: $entry.name}], cells: [{text: $entry.name}, "catalog_kind_\($entry.returns)", ($entry.flags, $first, ($entry.arguments | length) | tostring)]} as $function
      | .members += [$entry.defaults[][1][]] | .defaults += $defaults | .properties += $rows | .functions += [$function]
      | .order += [{uses: $defaults}] + $rows + [$function])
  | (.members | map({row: {uses: [{text: .[0]}], cells: [{text: .[0]}, "catalog_kind_any", "0", "0", "0", (slot_none | tostring)]}, value: {after: .[1]}})) as $members
  | .properties += ($members | map(.row)) | .defaults += ($members | map(.value)) | .order += ($members | map({uses: (.row.uses + [.value])}));

def pool: # of uses, in order: {offsets, texts, size, names, lists}
  def add_text($text): if .offsets[$text] != null then . else .offsets[$text] = .size | .texts += [$text] | .size += ($text | utf8bytelength) + 1 end;
  def add_names($texts): reduce $texts[] as $text (.; add_text($text)
    | if .offsets[$text] >= basic_bit then error("the catalog's strings pass 32 KiB") else . end | .names += [.offsets[$text]]);
  reduce .[] as $use ({offsets: {}, texts: [], size: 0, names: [], lists: {}};
    if $use.text != null then add_text($use.text)
    elif $use.after != null then add_text($use.after) | if .offsets[$use.after] >= 65535 then error("the catalog's strings pass 64 KiB") else . end
    elif $use.list != null then ($use.list | tojson) as $key | if .lists[$key] != null then . else .lists[$key] = (.names | length) | add_names($use.list) end
    elif $use.mixed != null then ($use.mixed | tojson) as $key
      | if .lists[$key] != null then . else .lists[$key] = (.names | length) | .names += [basic_bit + $use.mixed[0], $use.mixed[1]] | add_names($use.mixed[2]) end
    else . end);

def cell($pool): if type == "string" then . elif has("text") then $pool.offsets[.text] | tostring elif has("after") then (if .after == null then 0 else $pool.offsets[.after] + 1 end) | tostring
  elif has("list") then (if .list == [] then 0 else $pool.lists[.list | tojson] end) | tostring else $pool.lists[.mixed | tojson] | tostring end;

def emit($symbol; $storage; $public; $definition; $shared): # of the tables: {lines, bytes}
  . as $tables
  | (.types | type_rows($shared)) as $types
  | (.functions | function_rows($types.properties | length; {})) as $functions
  | [.types[] | {after: .metadata}] as $metadata
  | ([($types.order + $functions.order)[].uses[]] + $metadata | pool) as $pool
  | def rows: map("{" + (.cells | map(cell($pool)) | join(", ")) + "}");
    def numbers_of: map(cell($pool)) | if any(.[]; . != "0") then . else [] end;
    [["names", "uint16_t", ($pool.names | map(tostring))],
     ["types", "CatalogType", ($types.types | rows)],
     ["properties", "CatalogProperty", ($types.properties + $functions.properties | rows)],
     ["functions", "CatalogFunction", ($functions.functions | rows)],
     ["locations", "CatalogLocation", ($types.locations | rows)],
     ["size_hints", "uint16_t", ($tables.hints | map(tostring))],
     ["defaults", "uint16_t", ($functions.defaults | numbers_of | if . == [] then . else [$types.properties[] | "0"] + . end)],
     ["type_metadata", "uint16_t", ($metadata | numbers_of)],
     ["bounds", "CatalogBound", ($types.bounds | rows)]] as $arrays
  | ($arrays | map({(.[0]): (if .[2] == [] then "NULL" else "\($symbol)_\(.[0])" end)}) | add) as $name
  | ($arrays | map({(.[0]): (.[2] | length)}) | add) as $count
  | {lines: ([$arrays[] | . as [$part, $type, $rows] | select($rows != []) | $rows | wrapped("\($storage)const \($type) \($symbol)_\($part)[] = {"; "};")[]]
       + ["\($storage)const char \($symbol)_strings[] ="] + [$pool.texts[] | "    \(c_string) \"\\000\""] + ["    \"\";"]),
     catalog: ([($tables.id // "" | c_string), ($tables.version | c_string), "\($symbol)_strings", $name.names, $name.types, $name.properties, $name.functions,
         ($tables | (.types | length), (.functions | length), .flags | tostring), $name.locations, "0x\($tables.hash)u", $definition, $name.size_hints, $name.defaults,
         $name.type_metadata, $name.bounds, ($types.bounds | length | tostring)] | wrapped("\($public)const ProtocolCatalog \($symbol) = {"; "};")),
     bytes: {strings: ($pool.size + 1), names: (2 * $count.names), types: (20 * $count.types), properties: (8 * $count.properties), functions: (8 * $count.functions),
       locations: (4 * $count.locations), defaults: (2 * $count.defaults), metadata: (2 * $count.type_metadata), bounds: (24 * $count.bounds)}};

# --- the basic catalog

def extend($extensions; $functions): # JUI's properties and functions added to the basic catalog's document
  def parts($name): ["components", $name] as $at | if getpath($at + ["allOf"]) != null then getpath($at + ["allOf"]) | keys[] | $at + ["allOf", .] else $at end;
  reduce ($extensions | to_entries[]) as $entry (.; . as $document
    | ([parts($entry.key) | . + ["properties"] | select(. as $path | $document | getpath($path) | type == "object" and has("component"))] | first) as $path
    | if $path == null then "\($entry.key) of basic_extensions.json is no component with properties of the Basic catalog" | refuse
      else setpath($path; getpath($path) + $entry.value) end)
  | if .functions as $own | any($functions | keys_unsorted[]; in($own)) then "a function of basic_functions.json is one of the Basic catalog now" | refuse else . end
  | .functions += $functions
  | ."$defs".anyFunction.oneOf += [$functions | keys_unsorted[] | {"$ref": "#/functions/\(.)"}];

def extension_listing($symbol; $extensions; $functions):
  ($extensions | map_values(keys_unsorted)) + {functions: ($functions | keys_unsorted)} | tojson
  | [range(0; length; 100) as $start | .[$start:$start + 100] | "    \(c_string)"]
  | ["const char \($symbol)_extensions[] ="] + .[:-1] + [.[-1] + ";"];

# --- reading the text of protocol/catalogs/basic.c

def table_block($name): (. / "protocol_catalog_basic_\($name)[] = {")[1] / "};" | .[0];
def table_rows($name): [table_block($name) | scan("\\{([^{}]*)\\}")[0] / "," | map(gsub("\\s"; ""))];
def table_texts: # each text by its place
  def signs: [scan("\\\\[0-7]{3}|\\\\.|[^\\\\]") | if test("^\\\\[0-7]{3}$") then [(.[1:2] | tonumber) * 64 + (.[2:3] | tonumber) * 8 + (.[3:4] | tonumber)] | implode elif startswith("\\") then .[1:] else . end] | add // "";
  reduce ((. / "protocol_catalog_basic_strings[] =")[1] / ";\n" | .[0] | scan("\"((?:\\\\.|[^\"])*)\" \"\\\\000\"")[0] | signs) as $text ({at: 0, texts: {}};
    .texts[.at | tostring] = $text | .at += ($text | length) + 1) | .texts;

def enum_slices: # where its names hold a list of two or more enum values, by the list as JSON
  (table_block("names") | [scan("[0-9]+") | tonumber]) as $names | table_texts as $texts
  | reduce (table_rows("properties")[] | select(.[1] | IN("catalog_kind_enum", "catalog_kind_dynamic_enum")) | [.[3:5][] | tonumber] | select(.[1] >= 2)) as [$first, $count] ({};
      ([$names[$first:$first + $count][] | $texts[tostring]] | tojson) as $key | if has($key) then . else .[$key] = $first end);
