#!/usr/bin/env bash
# tools/agent_index/tests/agent_index_test.sh: agent_index.sh stays in its size, names or counts each component and package, in order, with the properties
# of its catalog, names folders that are there, and gives the same bytes twice. Exit 0: all hold.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
index="$here/../agent_index.sh"
work="$(mktemp -d)"
trap 'rm -r "$work"' EXIT
passed=0 failed=0
holds() { local what="$1"; shift; if "$@"; then passed=$((passed + 1)); else echo "agent_index_test: FAIL: $what" >&2; failed=$((failed + 1)); fi; }

mkdir -p "$work/demo/catalogs/"{demo,helper}
jq -n '{catalogId: "io.example.demo.v1", description: "Demo catalog for agent index tests.",
  components: ([range(120) | "Widget\(1000 + . | tostring | .[1:])" as $name | {($name): {description: "Widget number \(.) \("x" * 50)",
    properties: {component: {const: $name}, label: {type: "string"}, value: {type: "number"}, weight: {type: "number"}}}}] | add)}' > "$work/demo/catalogs/demo/catalog.json"
echo "# Helper module without a catalog." > "$work/demo/catalogs/helper/BUCK"
printf 'name\tmemory_bytes\n%s' "$(printf '%s\t1024\n' core demo helper)" > "$work/demo/catalogs/windows.tsv"
mkdir -p "$work/small/catalogs/tiny"
jq -n '{description: "One.  Two.", components: {
  Wide: {description: "A component whose first sentence is much longer than the map has room for. Second.", properties: {component: {}, label: {}, weight: {}}, allOf: [{properties: {label: {}, size: {}}}, {}]},
  Short: {description: "Says it all! And more.", properties: {component: {}}}, Bare: {properties: {value: {}}}}}' > "$work/small/catalogs/tiny/catalog.json"
printf 'name\ntiny\n' > "$work/small/catalogs/windows.tsv"
cat > "$work/small/wanted" << 'END'
tiny.Wide  A component whose first sentence is much longer than... (label,size)
tiny.Short  Says it all!
tiny.Bare  value
catalogs/tiny  One.
END
"$index" "$work/small" > "$work/small/map"
"$index" > "$work/own"
"$index" "$root" 100000 > "$work/full"
"$index" "$work/demo" > "$work/big"
LC_ALL=C LANG=C "$index" "$root" > "$work/again"

size_fits() { [ "$(wc -c < "$1")" -le 5120 ]; }
counted() { # counted FILE COMPONENTS PACKAGES: its lines and the numbers of its last line make these
  awk -v components="$2" -v packages="$3" '
    /^[.][.][.]  / { ended = NR; for (at = 2; at < NF; at++) { if ($(at + 1) ~ /^components?$/) components -= $at; if ($(at + 1) ~ /^packages?$/) packages -= $at } next }
    $1 ~ "/" { packages--; next } { components-- }
    END { exit !(components == 0 && packages == 0 && (!ended || ended == NR)) }' "$1"
}
formed() { ! grep -qvE '^[^ ]+  [^ ].*$' "$1" && [ -z "$(tail -c 1 "$1")" ]; }
folders_there() { ! grep -oE '^(packages|catalogs)/[^ ]+' "$1" | while read -r folder; do [ -e "$root/$folder" ] || echo "$folder"; done | grep .; }
properties_of_catalogs() { # the full map has each component of the packages with just its properties, in the order of the catalogs
  for file in "$root"/catalogs/*/catalog.json; do
    jq -r --arg package "$(basename "$(dirname "$file")")" '.components // {} | to_entries[] | "\($package).\(.key) \([.value.properties // {} | keys_unsorted[] | select(. != "component" and . != "weight")] | join(","))"' "$file"
  done > "$work/wanted"
  grep -vE '^(basic[.]|packages/|catalogs/|[.]{3} )' "$work/full" > "$work/shown"
  awk 'NR == FNR { name[NR] = $1; names[NR] = $2; wanted = NR; next }
    { text = substr($0, length($1) + 3); ending = " (" names[FNR] ")"; bare = text !~ / /
      if ($1 != name[FNR]) bad = 1
      else if (names[FNR] == "") bad = bad || text ~ /[(][^ ()]*[)]$/
      else if (text != names[FNR] && (bare || substr(text, length(text) - length(ending) + 1) != ending)) bad = 1 }
    END { exit bad || FNR != wanted }' "$work/wanted" "$work/shown"
}
basic_first() { # the basic components lead, as many as the tables hold, and a few are as they must be
  local count
  count="$(grep -c '^basic[.]' "$work/full")"
  [ "$count" -ge 18 ] && [ "$(head -n "$count" "$work/full" | grep -c '^basic[.]')" = "$count" ] && grep -q '^basic[.]Text  text,' "$work/full" && ! grep -qE '[,( ]weight[,)]|[,( ]weight$' "$work/full"
}
components="$(($(grep -c '^basic[.]' "$work/full") + $(jq -s 'map(.components // {} | length) | add' "$root"/catalogs/*/catalog.json)))"
packages="$(($(wc -l < "$root/catalogs/windows.tsv") - 1))"
holds "the map of this repository fits" size_fits "$work/own"
holds "a large map fits" size_fits "$work/big"
holds "a large map says what it left out" grep -q '^[.][.][.]  [0-9]* components and 3 packages left out[.]$' "$work/big"
holds "each component and package is named or counted" counted "$work/own" "$components" "$packages"
holds "nothing is left out of the full map" counted "$work/full" "$components" "$packages"
holds "each one of the large map is named or counted" counted "$work/big" 120 3
holds "each component has the properties of its catalog" properties_of_catalogs
holds "the basic components lead" basic_first
holds "the same bytes twice, whatever the locale" cmp -s "$work/own" "$work/again"
for file in own full big; do holds "each line of $file has a name and a text" formed "$work/$file"; done
holds "the folders are there" folders_there "$work/full"
holds "a package without a folder in packages/ is named by its catalog folder" grep -q '^catalogs/regex  ' "$work/full"
holds "a small map is the wanted text: whole words, the first sentence, the properties of allOf" cmp -s "$work/small/map" "$work/small/wanted"
echo "agent_index_test: $passed passed, $failed failed"
[ "$failed" = 0 ]
