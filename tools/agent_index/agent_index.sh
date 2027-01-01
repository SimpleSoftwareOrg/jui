#!/usr/bin/env bash
# tools/agent_index/agent_index.sh [ROOT [BYTES]]: a map of JUI's catalogs and packages in at most 5 KiB (BYTES), for the brief of an agent: a line for each
# component with its properties, then for each package; the last line counts what did not fit. The same files give the same bytes.
set -euo pipefail
export LC_ALL=C.UTF-8
[ $# -le 2 ] || { echo "usage: agent_index.sh [ROOT [BYTES]]" >&2; exit 2; }
here="$(cd "$(dirname "$0")" && pwd)"
root="${1:-$here/../..}"
basic="$root/protocol/catalogs/basic.c"
[ -f "$basic" ] || basic=/dev/null
catalogs() { for file in "$root"/catalogs/*/catalog.json; do jq -c --arg name "$(basename "$(dirname "$file")")" '{($name): .}' "$file"; done | jq -s add; }
packages() { # each package of windows.tsv: its name, its folder, the first remark of its BUCK file
  local name folder
  tail -n +2 "$root/catalogs/windows.tsv" | cut -f1 | while read -r name; do
    folder="catalogs/$name"
    [ ! -e "$root/packages/$name" ] || folder="packages/$name"
    jq -nc '$ARGS.positional' --args "$name" "$folder" "$(sed -n '/^[ \t]*#/ { s/^[ \t#]*//; p; q; }' "$root/catalogs/$name/BUCK" 2> /dev/null || true)"
  done
}
jq -rn -L "$here/../catalog" --argjson limit "${2:-5120}" --rawfile basic "$basic" --slurpfile catalogs <(catalogs) --slurpfile packages <(packages) '
  include "gen";
  def shorten($most): # the first sentence, in whole words
    gsub("\\s+"; " ") | sub("^ "; "") | sub(" $"; "") | (capture("^(?<first>.+?[.!?])(?:\\s|$)").first // .)
    | if length <= $most then . else .[:$most - 3] | (sub(" [^ ]*$"; "") | sub("[,;:]+$"; "") | select(. != "")) // . | . + "..." end;
  def shown: reduce (.[] | select(IN("component", "weight") | not)) as $name ([]; if index([$name]) != null then . else . + [$name] end) | join(",");
  def left_out($components; $packages):
    def many($word): if . == 0 then empty elif . == 1 then "1 \($word)" else "\(.) \($word)s" end;
    "...  \([($components | many("component")), ($packages | many("package"))] | join(" and ")) left out.";
  $catalogs[0] as $catalogs
  | [(if $basic == "" then empty else
        ($basic | table_texts) as $texts | [$basic | table_rows("properties")[] | $texts[.[0]]] as $names
        | $basic | table_rows("types")[] | (.[2:4] | map(tonumber)) as [$first, $count] | "basic.\($texts[.[0]])  \($names[$first:$first + $count] | shown)" end),
     ($catalogs | to_entries[] | .key as $package | .value.components // {} | to_entries[] | .value as $component
      | ($component.description // "" | shorten(56)) as $words | ([$component, ($component.allOf // [])[] | objects | .properties // {} | keys_unsorted[]] | shown) as $names
      | "\($package).\(.key)  \(if $words != "" and $names != "" then "\($words) (\($names))" else $words + $names end)")] as $components
  | [$packages[] | . as [$name, $folder, $remark] | "\($folder)  \(if $catalogs[$name] then $catalogs[$name].description // "" else $remark end | shorten(64))"] as $folders
  | ($components + $folders) as $lines
  | def rest($count): left_out([($components | length) - $count, 0] | max; ($folders | length) - ([$count - ($components | length), 0] | max));
    {count: 0, used: 0}
  | until(.count == ($lines | length) or .full;
      .count as $count | (.used + ($lines[$count] | utf8bytelength) + 1) as $used
      | if $used + (if $count + 1 == ($lines | length) then 0 else (rest($count + 1) | utf8bytelength) + 1 end) > $limit then .full = true else .count += 1 | .used = $used end)
  | $lines[:.count][], if .full then rest(.count) else empty end'
