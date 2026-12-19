def leaves($type):
  to_entries[] | select(.key | startswith("$") | not) | .key as $name | .value as $node
  | if ($node | has("$value"))
    then {path: [$name], type: ($node["$type"] // $type), value: $node["$value"]}
    else ($node | leaves($node["$type"] // $type)) | .path |= [$name] + .
    end;

def merge: reduce .[] as $document ({}; . * $document);

def reference: if type == "string" and test("^\\{[^{}]+\\}$") then ltrimstr("{") | rtrimstr("}") else null end;

def resolved($table):
  . as $entry
  | ($entry.value | reference) as $target
  | if $target == null then $entry
    elif ($table | has($target)) then ($table[$target] | resolved($table)) as $inner | $entry | .type = $inner.type | .value = $inner.value
    else error("unresolved alias " + $target)
    end;

def text:
  if .type == "color" then
    (.value.components | map(. * 255 | round)) as $channel
    | ([$channel[], (.value.alpha // 1)] | map(tostring) | join(" ")) as $joined
    | "color\t" + $joined
  elif (.type == "dimension" or .type == "duration") then "number\t" + (.value.value | tostring)
  elif .type == "number" then "number\t" + (.value | tostring)
  elif .type == "cubicBezier" then "bezier\t" + (.value | map(tostring) | join(" "))
  else error("unsupported token type " + (.type // "none"))
  end;

merge | [leaves(null) | {key: (.path | join(".")), value: .}] | from_entries as $table
| $table | to_entries[] | .value |= resolved($table) | .key + "\t" + (.value | text)
