#!/usr/bin/env bash
# tools/tokens/tests/tokens_test.sh: the theme compiler on fixed inputs. Exit 0: every case holds.
#   - the resolver reproduces Ant Design's own values (tools/tokens/reference) for the default seed and four other seeds, light and dark;
#   - aliases of DTCG files resolve, unknown densities, algorithms and aliases are refused;
#   - the committed theme_slots.h and src/*.c are what generate.sh writes now.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
tools="$here/.."
root="$(cd "$tools/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0

expect() { # expect NAME WANTED-EXIT COMMAND...
  local name="$1" wanted="$2" got=0
  shift 2
  "$@" > "$work/out" 2>&1 || got=$?
  if [ "$got" = "$wanted" ]; then echo "ok   $name"; else echo "FAIL $name: exit $got, wanted $wanted"; sed 's/^/     /' "$work/out" | head -20; failed=1; fi
}

same() { # same NAME EXPECTED-FILE COMMAND...: the command's output is the file
  local name="$1" wanted="$2"
  shift 2
  "$@" > "$work/got" 2> "$work/err" || true
  if diff -q "$wanted" "$work/got" > /dev/null; then echo "ok   $name"; else echo "FAIL $name"; diff "$wanted" "$work/got" | head -10 | sed 's/^/     /'; failed=1; fi
}

for mode in light dark; do
  same "ant $mode equals Ant Design 6.7.4" "$tools/reference/ant-6.7.4-$mode.tsv" "$tools/resolve.sh" "$root/theme/matrix.json" ant "$mode" comfortable
done

for directory in "$here"/cases/*/; do
  name="$(basename "$directory")"
  mkdir -p "$work/$name/tokens/case"
  cp "$root/theme/slots.txt" "$work/$name/slots.txt"
  cp "$directory"/*.tokens.json "$work/$name/tokens/case/"
  echo '{"entries": [{"theme": "ant", "mode": "light", "density": "comfortable", "files": ["case/seed", "case/light"]},
                      {"theme": "ant", "mode": "dark", "density": "comfortable", "files": ["case/seed", "case/dark"]}]}' > "$work/$name/matrix.json"
  for mode in light dark; do
    same "seed $name $mode equals Ant Design" "$directory/$mode.tsv" "$tools/resolve.sh" "$work/$name/matrix.json" ant "$mode" comfortable
  done
done

mkdir -p "$work/alias/tokens/case"
cp "$root/theme/slots.txt" "$work/alias/slots.txt"
cp "$root"/theme/tokens/ant/*.tokens.json "$work/alias/tokens/case/"
jq '.color.info["$value"] = "{color.primary}"' "$root/theme/tokens/ant/seed.tokens.json" > "$work/alias/tokens/case/seed.tokens.json"
echo '{"entries": [{"theme": "ant", "mode": "light", "density": "comfortable", "files": ["case/seed", "case/light"]}]}' > "$work/alias/matrix.json"
same "an alias resolves to its target" "$tools/reference/ant-6.7.4-light.tsv" "$tools/resolve.sh" "$work/alias/matrix.json" ant light comfortable
jq '.color.info["$value"] = "{color.missing}"' "$root/theme/tokens/ant/seed.tokens.json" > "$work/alias/tokens/case/seed.tokens.json"
expect "an unresolved alias is refused" 2 "$tools/resolve.sh" "$work/alias/matrix.json" ant light comfortable
expect "a density the theme lacks is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" ant light compact
expect "an axis the theme cannot resolve yet is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" ant light comfortable "scale=200,contrast=normal,motion=full"
expect "an entry the matrix lacks is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" ant light touch

mkdir -p "$work/generated"
cp -r "$root/theme/matrix.json" "$root/theme/slots.txt" "$root/theme/tokens" "$work/generated/"
"$tools/generate.sh" "$work/generated/matrix.json"
expect "theme_slots.h is current" 0 diff "$root/theme/theme_slots.h" "$work/generated/theme_slots.h"
for file in "$work"/generated/src/*.c; do
  expect "src/$(basename "$file") is current" 0 diff "$root/theme/src/$(basename "$file")" "$file"
done

exit "$failed"
