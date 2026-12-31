def rows($text):
  [ $text | split("\n")[] | select(. != "" and (startswith("#") | not)) | split("\t") ];

def values_of($text):
  ($text | split(",") | map(select(. != "")) | unique);

def owner($place):
  if ($place | contains("(")) then ($place | split("(")[0]) + "()" else ($place | split(".")[0]) end;

. as $in
| (rows($base)) as $base_rows
| (rows($head)) as $head_rows
| (rows($breaks)) as $break_rows
| ($break_rows | map(select(length != 4 or ((.[3] | gsub("^[ \t]+|[ \t]+$"; "")) | length) < 10)) | .[0]) as $break_bad
| ($head_rows | map(select(length != 5)) | .[0]) as $head_bad
| ($base_rows | map(select(length != 5)) | .[0]) as $base_bad
| if $break_bad != null then
    {error: ("names: " + $breaks_path + ": a line is catalog, place, what and why (at least 10 letters): " + ($break_bad | tostring)), found: [], count: 0}
  elif $head_bad != null then
    {error: ("names: " + $head_path + ": not 5 columns: " + ($head_bad | tostring)), found: [], count: 0}
  elif $base_bad != null then
    {error: ("names: " + $base_path + ": not 5 columns: " + ($base_bad | tostring)), found: [], count: 0}
  else
    (INDEX($base_rows[]; .[0] + "\u0000" + .[1])) as $base_map
    | (INDEX($head_rows[]; .[0] + "\u0000" + .[1])) as $head_map
    | ($break_rows | map({key: (.[0] + "\u0000" + .[1] + "\u0000" + .[2]), value: 1}) | from_entries) as $known
    | (($base_rows | map(
          ($head_map[.[0] + "\u0000" + .[1]]) as $now
          | if $now == null then [[.[0], .[1], "gone"]]
            else
              [ (if $now[2] != .[2] then [.[0], .[1], "type"] else empty end),
                (if (((values_of(.[4]) - values_of($now[4])) | length) > 0) and ($now[2] == .[2]) then [.[0], .[1], "value"] else empty end),
                (if ($now[3] != "-") and (.[3] == "-") then [.[0], .[1], "required"] else empty end) ]
            end) | add)
        + ($head_rows | map(
             select(($base_map[.[0] + "\u0000" + .[1]] == null) and (.[3] != "-") and ($base_map[.[0] + "\u0000" + (owner(.[1]))] != null))
             | [.[0], .[1], "required"]))) as $breaks_found
    | ($breaks_found | map(select(. as $b | ($known[$b[0] + "\u0000" + $b[1] + "\u0000" + $b[2]] == null)))) as $found_breaks
    | {error: null,
       found: [ $found_breaks[] | "names: " + .[0] + " " + .[1] + ": " + .[2] + ". Stored screens use it. Keep it, or list the break in catalogs/breaks.tsv with its reason" ],
       count: ($head_map | length)}
  end
