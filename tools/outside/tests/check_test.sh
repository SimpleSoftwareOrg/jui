#!/usr/bin/env bash
# tools/outside/tests/check_test.sh: tools/outside/check.sh is quiet on this checkout and names each planted difference; and the esbuild that
# tools/web/minify.sh fetches lies at the place of its row and has its sum.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; failed=1; }
if "$root/tools/outside/check.sh"; then ok "the list and the scripts agree"; else bad "the list and the scripts differ"; fi
planted() { # planted NAME WORDS FILE SED: the check fails with WORDS once SED has changed FILE of a copy
  local said
  rm -rf "$work/copy" && mkdir -p "$work/copy"
  cp -R "$root/tools" "$work/copy/tools"
  sed -i -E "$4" "$work/copy/$3"
  if cmp -s "$root/$3" "$work/copy/$3"; then bad "$1: nothing was planted"; return; fi
  if said="$("$root/tools/outside/check.sh" "$work/copy" 2>&1)"; then bad "$1: not seen"; return; fi
  if grep -q -F "$2" <<< "$said"; then ok "$1"; else bad "$1: it says $said"; fi
}
list=tools/outside/programs.tsv
planted "a raised version without its row" "tools/web/minify.sh downloads a program that has no row" tools/web/minify.sh 's/^version="[^"]*"/version="9.9.9"/'
planted "a program without a row" "tools/web/minify.sh downloads a program that has no row" "$list" '/^esbuild/d'
planted "a new script that downloads" "tools/style/check.sh downloads a program that has no row" tools/style/check.sh '1s/$/\ncurl -o out https:\/\/example.org\/one/'
planted "a # before the call" "tools/style/check.sh downloads a program that has no row" tools/style/check.sh '1s/$/\n[ "$#" = 9 ] || curl -o out one/'
planted "a call at the end of a line" "tools/style/check.sh downloads a program that has no row" tools/style/check.sh '1s/$/\ncurl\\\n  -o out one/'
planted "a file that is no .sh" "tools/llvm/BUCK downloads a program that has no row" tools/llvm/BUCK '$s/$/\nx = "wget one"/'
planted "a second download in one script" "names curl or wget on more than one line" tools/web/minify.sh '$s/$/\ncurl -o out one/'
planted "another sum of the program" "name different sums of the program" tools/web/minify.sh 's/^version=.*/&\nprogram_sha256="0"/'
planted "another sum of the archive" "name different sums of the archive" tools/web/minify.sh 's/^integrity="./&A/'
planted "a script without a sum of its archive" "name different sums of the archive" tools/web/minify.sh '/^integrity=/d'
planted "a place without its version" "does not name its version" "$list" 's/^esbuild-0/esbuild-1/'
planted "a row without a script" "no script downloads esbuild-1.0.0/bin/one" "$list" '$s/$/\nesbuild-1.0.0\/bin\/one\t'"$(printf '%064d' 7)"'\thttps:\/\/example.org\/one.tgz\tsha256:'"$(printf '%064d' 7)"'\tbin\/one/'
planted "a place that leaves the folder" "is not PLACE, SHA-256, URL, SUM and MEMBER" "$list" 's/^esbuild-/..\/esbuild-/'
planted "a place that stands twice" "a place stands twice" "$list" '$p'
export JUI_TOOLS_CACHE="${JUI_TOOLS_CACHE:-$root/buck-out/jui-tools}"
mkdir -p "$work/in" && echo 'export const one = 1;' > "$work/in/one.js"
env -u ESBUILD "$root/tools/web/minify.sh" "$work/in" "$work/out"
IFS=$'\t' read -r place sum _ < <(grep '^esbuild-' "$root/$list")
if [ "$(sha256sum < "$JUI_TOOLS_CACHE/$place" | cut -d ' ' -f 1)" = "$sum" ]; then ok "esbuild is the one of its row"; else bad "esbuild is not the one of its row"; fi
exit "$failed"
