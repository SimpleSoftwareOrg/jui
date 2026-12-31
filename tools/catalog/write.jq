def target_of($ref; $doc):
  reduce ($ref | ltrimstr("#/") | split("/"))[] as $part ($doc; if type == "object" then .[$part] else null end);

def local($s; $doc):
  def once($x):
    if ($x | type) == "object" and (($x["$ref"] // null) | type) == "string" and ($x["$ref"] | startswith("#/")) then
      (target_of($x["$ref"]; $doc)) as $t
      | if ($t | type) == "object" then ($t + ($x | del(."$ref"))) else $x end
    else $x end;
  reduce range(0; 16) as $i ($s; once(.));

def common_kind($s):
  if ($s | type) == "object" and (($s["$ref"] // null) | type) == "string" and ($s["$ref"] | contains("#/$defs/")) then
    ({"DynamicString":"dynamic_string","DynamicNumber":"dynamic_number","DynamicBoolean":"dynamic_boolean",
      "DynamicStringList":"dynamic_string_list","DynamicValue":"dynamic_value","DataBinding":"binding",
      "FunctionCall":"dynamic_value","ComponentId":"component_id","Child":"component_id","ChildList":"child_list",
      "Action":"action"})[ ($s["$ref"] | split("/") | .[-1]) ] // null
  else null end;

def enum_of($s):
  if ($s | type) == "object" then
    if ($s["enum"]? | type) == "array" then [ $s["enum"][] | tostring ]
    elif ($s | has("const")) then [ $s["const"] | tostring ]
    else null end
  else null end;

def widened($k): if $k[0] == "binding" then ["dynamic_value", null] else $k end;

def array_kind($s; $doc):
  ((local($s["items"]; $doc)) // {}) as $items
  | if ($items | type) == "object" and (common_kind($items)) == "component_id" then ["component_list", null]
    else ["array", null] end;

def branch_result($kinds):
  ($kinds | map(.[0])) as $names
  | ($kinds | map(select(.[0] == "enum") | .[1]) | .[0]) as $values
  | if ($values != null) and ($names | all(. == "enum" or . == "dynamic_value" or . == "object")) then ["dynamic_enum", $values]
    elif ($names | unique | length) == 1 then $kinds[0]
    else ["any", null] end;

def classify($s; $doc):
  (local($s; $doc)) as $ls
  | if ($ls | type) != "object" or ($ls == {}) then ["any", null]
    elif (common_kind($ls)) != null then [common_kind($ls), null]
    elif (enum_of($ls)) != null then ["enum", enum_of($ls)]
    elif (($ls["oneOf"]? // null) | type) == "array" and (($ls["oneOf"] | length) > 0) then branch_result([ $ls["oneOf"][] | widened(classify(.; $doc)) ])
    elif (($ls["anyOf"]? // null) | type) == "array" and (($ls["anyOf"] | length) > 0) then branch_result([ $ls["anyOf"][] | widened(classify(.; $doc)) ])
    elif (($ls["allOf"]? // null) | type) == "array" and (($ls["allOf"] | length) > 0) then classify($ls["allOf"][0]; $doc)
    else
      (if ($ls["type"]? // null | type) == "string" then
        ({"string":"string","number":"number","integer":"number","boolean":"boolean","object":"object","array":"array"})[$ls["type"]] // null
      else null end) as $kind
      | if $kind == "array" then array_kind($ls; $doc) else [($kind // "any"), null] end
    end;

def refs($v):
  if ($v | type) == "object" then [ $v["$ref"]? // empty ] + ([ $v[] | refs(.) ] | add // [])
  elif ($v | type) == "array" then [ $v[] | refs(.) ] | add // []
  else [] end;

def union_names($doc; $name):
  (($doc["$defs"] // {})[$name] // {})["oneOf"] as $branches
  | if ($branches | type) == "array" then [ $branches | refs(.)[] | select(startswith("#/")) | split("/") | .[-1] ] else null end;

def object_parts($s; $doc):
  (local($s; $doc)) as $ls
  | ($ls["allOf"] // []) as $allof
  | ([ $allof[] | object_parts(.; $doc) ] | (add // [])) as $sub
  | [$ls] + $sub;

def merge_props($flat):
  reduce $flat[] as $p ({order: [], index: {}};
    if (.index[$p[0]] // null) != null then .order[.index[$p[0]]] = $p
    else .index[$p[0]] = (.order | length) | .order += [$p] end) | .order;

def object_rows($s; $doc; $skip):
  (object_parts($s; $doc)) as $parts
  | ($parts | map( ((.properties // {}) | to_entries | map(select(.key as $k | (($skip | index($k)) == null))) | map([.key, .value])) )) as $flat_parts
  | (($flat_parts | add) // []) as $flat
  | (merge_props($flat)) as $props
  | ($parts | map( [ ((.required // []) | .[] | select(. as $r | (($skip | index($r)) == null))) ] )) as $req_parts
  | (($req_parts | add) // []) as $req_flat
  | ($req_flat | reduce .[] as $r ([]; if ((. | index($r)) == null) then . + [$r] else . end)) as $required
  | ([ $props[] as $p | [ $p[0], (classify($p[1]; $doc))[0], (classify($p[1]; $doc))[1], (($required | index($p[0])) != null) ] ])
    + [ $required[] as $r | select((($props | map(.[0]) | index($r)) == null)) | [ $r, "any", null, true ] ];

def component_rows($name; $schema; $doc):
  (object_rows($schema; $doc; ["id","component","@catalogId","@accessibility","@metadata","@checks"])) as $props
  | [ [ $name, "component", "-", "" ] ]
    + [ $props[] as $row | [ ($name + "." + $row[0]), $row[1], (if $row[3] then "required" else "-" end), (($row[2] // []) | sort | join(",")) ] ];

def function_rows($name; $schema; $doc):
  (local($schema; $doc)) as $ls
  | (local((($ls["properties"] // {})["args"] // {}); $doc)) as $args
  | (if ($args | type) == "object" then object_rows($args; $doc; []) else [] end) as $arg_rows
  | (({"string":"string","number":"number","boolean":"boolean","array":"array","object":"object","void":"void","validationResult":"validation","any":"any"})[$ls["returnType"]] // "any") as $returns
  | [ [ ($name + "()"), $returns, "-", "" ] ]
    + [ $arg_rows[] as $row | [ ($name + "(" + $row[0] + ")"), $row[1], (if $row[3] then "required" else "-" end), (($row[2] // []) | sort | join(",")) ] ];

def extend($doc; $ext; $funcs):
  reduce ($ext | to_entries)[] as $entry ($doc;
    (.components[$entry.key] // error("basic_extensions.json: the Basic catalog has no component \($entry.key)")) as $component
    | (if $component | has("allOf") then ["allOf", ($component.allOf | to_entries[] | select(.value | (.properties // {}) | has("component")) | .key)][:2]
       elif ($component.properties // {}) | has("component") then [] else [null] end) as $part
    | if $part == ["allOf"] or $part == [null] then error("basic_extensions.json: \($entry.key) has no part with the property component") else . end
    | (["components", $entry.key] + $part + ["properties"]) as $place | setpath($place; getpath($place) + $entry.value))
  | (($funcs | keys) - (($funcs | keys) - (.functions | keys))) as $twice
  | if $twice != [] then error("basic_functions.json: \($twice | join(", ")) is one of the Basic catalog now") else . end
  | .functions += $funcs
  | .["$defs"].anyFunction.oneOf += [$funcs | keys_unsorted[] | {"$ref": "#/functions/\(.)"}];

. as $doc0
| (if ($basic == "1") then extend($doc0; ($ext[0] // {}); ($funcs[0] // {})) else $doc0 end) as $doc
| (if ($basic == "1") then "basic" else $doc["catalogId"] end) as $cid
| (union_names($doc; "anyComponent")) as $comp_names
| (union_names($doc; "anyFunction")) as $func_names
| (($doc["components"] // {} | to_entries | map(select(.key as $k | ($comp_names == null or ($comp_names | index($k) != null)))))) as $comps
| (($doc["functions"] // {} | to_entries | map(select(.key as $k | ($func_names == null or ($func_names | index($k) != null)))))) as $funcs
| ([ $comps[] as $entry | component_rows($entry.key; $entry.value; $doc)[] ]
   + [ $funcs[] as $entry | function_rows($entry.key; $entry.value; $doc)[] ]) as $rows
| $rows[] | ([ $cid ] + .) | @tsv
