#!/usr/bin/env bash
# tools/packages/tests/windows_test.sh: the window table generator and the catalog tool on small inputs. Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
windows="$here/../windows.sh"
catalog="$here/../catalog.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work" "${probe:-}"' EXIT
failed=0
check() { # check NAME CONDITION...
  local name="$1"
  shift
  if "$@"; then echo "ok   $name"; else echo "FAIL $name"; failed=1; fi
}
fails() { ! "$@" > /dev/null 2>&1; }
header=$'name\tmemory_bytes\ttable_slots\tstack_bytes'
printf '%s\ncore\t4096\t8\t1024\nnav\t2048\t4\t512\nchart\t1024\t2\t256\n' "$header" > "$work/good.tsv"
"$windows" layout "$work/good.tsv" > "$work/layout"
check "windows follow the null guard in table order" grep -qx $'nav\t0\t5120\t7168\t9\t13\t512' "$work/layout"
check "the second package gets slot 1" grep -qx $'chart\t1\t7168\t8192\t13\t15\t256' "$work/layout"
check "the total is the end of the last window, in whole pages" grep -qx $'total\t8192\t1\t15' "$work/layout"
check "link flags place the window and size the shared memory" \
  test "$("$windows" flags "$work/good.tsv" chart)" = "--import-memory --import-table --initial-memory=65536 --max-memory=65536 --global-base=7168 --table-base=13 -z stack-size=256"
check "the C table lists the package windows only" test "$("$windows" c "$work/good.tsv" | grep -c '^    {')" = 2
check "the JSON names every window" test "$("$windows" json "$work/good.tsv" | jq '.windows | length')" = 3
check "windows past the limit fail" fails env LIMIT=8000 "$windows" layout "$work/good.tsv"
printf '%s\nnav\t2048\t4\t512\n' "$header" > "$work/no_core.tsv"
check "a table without core first fails" fails "$windows" layout "$work/no_core.tsv"
printf '%s\ncore\t4096\t8\t1024\nnav\t2050\t4\t512\n' "$header" > "$work/odd.tsv"
check "a size not a multiple of 16 fails" fails "$windows" layout "$work/odd.tsv"
printf '%s\ncore\t4096\t8\t1024\nnav\t512\t4\t512\n' "$header" > "$work/stack.tsv"
check "a stack as large as its window fails" fails "$windows" layout "$work/stack.tsv"
printf '%s\ncore\t4096\t8\t1024\nnav\t512\t4\t16\nnav\t512\t4\t16\n' "$header" > "$work/twice.tsv"
check "a window named twice fails" fails "$windows" layout "$work/twice.tsv"
check "too many packages fail" fails env MAX_SLOTS=1 "$windows" layout "$work/good.tsv"
check "an unknown window has no flags" fails "$windows" flags "$work/good.tsv" table

cat > "$work/catalog.json" <<'JSON'
{"catalogId": "org.example.test.v1", "components": {
  "Pane": {"type": "object", "properties": {"component": {"const": "Pane"}, "title": {}, "side": {"enum": ["left", "right"]},
    "children": {}, "body": {"$ref": "common_types.json#/$defs/Child"}, "weight": {}}},
  "Mark": {"allOf": [{"$ref": "x"}, {"properties": {"component": {"const": "Mark"}, "size": {}}}]}}}
JSON
check "the layout lists slots, not children, weight or component" \
  test "$("$catalog" layout "$work/catalog.json")" = "$(printf 'org.example.test.v1\nPane\ttitle,side\nMark\tsize')"
check "the JSON gives every component weight at slot 7" \
  test "$("$catalog" json "$work/catalog.json" | jq -c '[.components[] | .properties[-1] | [.name, .slot]] | unique')" = '[["weight",7]]'
"$catalog" header "$work/catalog.json" test > "$work/catalog.h"
check "kinds follow the components" grep -qx '    test_mark = 1,' "$work/catalog.h"
check "slots follow the properties" grep -qx '    test_pane_side = 1,' "$work/catalog.h"
check "enumeration values count from 1" grep -qx '    test_pane_side_right = 2,' "$work/catalog.h"
jq '."$defs" = {Word: {enum: ["low", "high"]}, Bound: {anyOf: [{"$ref": "#/$defs/Word"}, {"$ref": "common_types.json#/$defs/DataBinding"}]}}
  | .components.Pane.properties.title = {"$ref": "#/$defs/Bound", description: "A word"}' "$work/catalog.json" > "$work/words.json"
"$catalog" header "$work/words.json" test > "$work/words.h"
check "a word that may be bound counts its values from 1 too" grep -qx '    test_pane_title_high = 2,' "$work/words.h"
words() { jq -c --arg name "$1" '[.components[].properties[] | .. | objects | .["$ref"]? // empty] as $used | select(any($used[]; . == "#/$defs/" + $name)) | .["$defs"][$name].enum' "$here"/../../../catalogs/*/catalog.json | sort -u | wc -l; }
check "a tone is one list of words in every catalog that has one" [ "$(words ToneWord)" = 1 ]
check "a sign is one list of words in every catalog that has one" [ "$(words SignWord)" = 1 ]
# Two branches that fill two neighbouring parts: each changes every line of its part in FILE and adds one below.
root="$here/../../.."
# An entry of a page or a base starts its line; the same word inside another entry is a property (`badge:` of a ProductTile).
entry() { case "$1" in *.mjs) printf '^  %s:' "$2" ;; *.c) printf '^    {[A-Z]+, "%s"},' "$2" ;; *) printf '(^|\t)%s\t' "$2" ;; esac; } # entry FILE PART: the pattern of its lines
filled() { awk -v entry="$(entry "$2" "$1")" '{hit = $0 ~ entry} last && !hit {print "one more"} {print hit ? $0 " filled" : $0; last = hit}' "$2"; }
merges() { # merges FILE PARTS...
  local file="$1" before="" part order
  shift
  mapfile -t order < <(for part in "$@"; do grep -nm1 -P "$(entry "$file" "$part")" "$file" | sed "s/:.*/ $part/"; done | sort -n | cut -d ' ' -f 2)
  [ "${#order[@]}" = "$#" ] || { echo "$file has a line of ${order[*]} only"; return 1; }
  for part in "${order[@]}"; do
    filled "$part" "$file" > "$work/theirs"
    [ -z "$before" ] || git merge-file -p "$work/ours" "$file" "$work/theirs" > /dev/null 2>&1 || { echo "$file: $before and $part collide"; return 1; }
    before="$part"
    mv "$work/theirs" "$work/ours"
  done
}
printf '  %s\n' 'tiles: page({ two: 1 }),' '' 'one: page(),' '' 'two: page(),' 'three: page(),' | sed 's/^  $//' > "$work/tight.mjs"
sed 's/^  three:/\n&/' "$work/tight.mjs" > "$work/apart.mjs"
check "two entries with a blank line between them merge" merges "$work/apart.mjs" one two three
check "two entries without one collide, also when another entry has a property of that name" fails merges "$work/tight.mjs" one two three
mapfile -t parts < <(for name in work code track mark; do jq -r '.components | keys_unsorted[]' "$root/catalogs/$name/catalog.json"; done)
mapfile -t pages < <(printf '%s\n' "${parts[@]}" | sed -E 's/([a-z])([A-Z])/\1_\2/g' | tr '[:upper:]' '[:lower:]')
for file in catalogs/hover.tsv catalogs/motion.tsv tools/scenario/gestures.tsv tools/scenario/explore/settings_base.mjs; do
  check "two branches that fill two parts merge in $file" merges "$root/$file" "${parts[@]}"
done
# In these two a part has lines only for what it does not do yet: a branch that draws it takes them out. Every line that is there still has to merge.
listed() { local part; for part in "${parts[@]}"; do if grep -qP "$(entry "$1" "$part")" "$1"; then echo "$part"; fi; done; } # listed FILE: the parts with a line in it
for file in tools/scenario/settings.tsv protocol/src/undrawn.c; do
  mapfile -t there < <(listed "$root/$file")
  check "two branches that fill two parts merge in $file" merges "$root/$file" "${there[@]}"
done
# What is a stub and what is drawn is said once, in undrawn.c; no table may say it otherwise.
has() { grep -qP "$(entry "$1" "$2")" "$1"; } # has FILE PART
stub_in() { has "$1" "$2" && grep -P "$(entry "$1" "$2")" "$1" | grep -qi 'a stub that draws its label'; } # stub_in TABLE PART
agree() { # agree NAMES UNDRAWN TABLE...: a part of NAMES is called a stub in every TABLE when UNDRAWN lists it, and in none when it does not
  local names="$1" undrawn="$2" part table
  shift 2
  while read -r part; do
    for table in "$@"; do
      if has "$undrawn" "$part"; then stub_in "$table" "$part" || { echo "$table does not call $part a stub, undrawn.c lists it"; return 1; }
      else ! stub_in "$table" "$part" || { echo "$table calls $part a stub, undrawn.c does not list it"; return 1; }; fi
    done
  done < "$names"
}
known() { ! sed -nE 's/^    \{[A-Z]+, "(.*)"\},$/\1/p' "$2" | grep -vxFf "$1"; } # known NAMES UNDRAWN: it lists parts of NAMES only
printf 'One\nTwo\n' > "$work/names"
printf '    {WORK, "One"},\n' > "$work/one.c"
printf 'work\tOne\tA stub that draws its label only\n\nwork\tTwo\tfield\n' > "$work/right.tsv"
printf 'work\tTwo\tfield\n' > "$work/lost.tsv"
printf 'work\tOne\tA stub that draws its label only\n\nwork\tTwo\ta stub that draws its label only\n' > "$work/left.tsv"
check "a stub and a drawn part, each called so, agree" agree "$work/names" "$work/one.c" "$work/right.tsv" "$work/right.tsv"
check "a stub without a line in one table is found" fails agree "$work/names" "$work/one.c" "$work/right.tsv" "$work/lost.tsv"
check "a drawn part that one table still calls a stub is found" fails agree "$work/names" "$work/one.c" "$work/right.tsv" "$work/left.tsv"
check "a list of known names holds" known "$work/names" "$work/one.c"
printf '    {WORK, "On"},\n' > "$work/on.c"
check "a name in undrawn.c that no catalog has is found" fails known "$work/names" "$work/on.c"
printf '%s\n' "${parts[@]}" > "$work/parts"
tables=("$root/catalogs/hover.tsv" "$root/catalogs/motion.tsv" "$root/tools/scenario/gestures.tsv" "$root/tools/scenario/settings.tsv")
check "undrawn.c names parts of the catalogs only" known "$work/parts" "$root/protocol/src/undrawn.c"
check "a part is a stub in every table or in none" agree "$work/parts" "$root/protocol/src/undrawn.c" "${tables[@]}"
check "two branches that fill two parts merge in tools/scenario/explore/motion_pages.mjs" merges "$root/tools/scenario/explore/motion_pages.mjs" "${pages[@]}"
hash="$("$catalog" hash "$work/catalog.json")"
check "the hash is the first 8 bytes of the file's SHA-256" test "$hash" = "0x$(sha256sum < "$work/catalog.json" | cut -c1-16)"
check "the header carries its low word" grep -qx "#define test_catalog_hash 0x${hash:10:8}u" "$work/catalog.h"
sed 's/"size"/"extent"/' "$work/catalog.json" > "$work/renamed.json"
check "renaming a property changes the hash" test "$("$catalog" hash "$work/catalog.json")" != "$("$catalog" hash "$work/renamed.json")"
jq '.components.Pane.properties += {a: {}, b: {}, c: {}, d: {}, e: {}, f: {}}' "$work/catalog.json" > "$work/wide.json"
check "the eighth property skips weight to slot 8" \
  test "$("$catalog" json "$work/wide.json" | jq -c '[.components[0].properties[] | select(.name == "f" or .name == "e") | .slot]')" = '[6,8]'
jq '.components.Pane.properties += {g: {}, h: {}, i: {}, j: {}, k: {}, l: {}, m: {}, n: {}}' "$work/wide.json" > "$work/wider.json"
check "more than 15 properties fail" fails "$catalog" hash "$work/wider.json"
printf '%s\ncore\t4096\t8\t1024\nnav\t2048\t4\t512\nregex\t1024\t2\t256\n' "$header" > "$work/parts.tsv"
printf 'nav' > "$work/nav.wasm"
printf 'regex' > "$work/regex.wasm"
release() { rm -rf "$work/release"; bash "$here/../release.sh" "$windows" "$catalog" "$work/parts.tsv" basic "$work/release" nav "$work/catalog.json" "$work/nav.wasm" "$@"; }
whole() { "$here/../release_check.sh" "$work/release"; }
release regex - "$work/regex.wasm"
check "a release with its files is whole" whole
check "a part has no hash and is not advertised" test "$(jq -c '[.catalogs.regex, (.supportedCatalogIds | index("regex"))]' "$work/release/manifest.json")" = '[{"package":"regex","slot":1},null]'
printf 'x' >> "$work"/release/regex.*.wasm
check "a release with another regex file fails" fails whole
rm "$work"/release/regex.*.wasm
check "a release without the regex file fails" fails whole
mkdir "$work/js"
printf 'import("./pictures.js" + again)' > "$work/js/main.js"
: > "$work/js/pictures.js"
scripts() { "$here/../release_check.sh" "$work/release" "$work/js"; }
release regex - "$work/regex.wasm"
check "a release with its scripts is whole" scripts
rm "$work/js/pictures.js"
check "a release without a script that another one loads fails" fails scripts
printf 'bring("text_input.js")' > "$work/js/main.js"
check "a release without a script that another one asks for by its name fails" fails scripts
release
check "a release whose manifest leaves out the regex fails" fails whole
check "the committed generated files are current" "$here/../check.sh"
probe="$here/../../../catalogs/nav/probe_$$.c"
: > "$probe"
check "C under catalogs/ fails the check" fails "$here/../check.sh"
rm -f "$probe"
exit "$failed"
