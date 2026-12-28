#!/usr/bin/env bash
# tools/web/minify.sh [--readable] SRC OUT: minifies every .js file of the directory SRC into OUT (same names, one file each, ES modules, so the
# worker and import URLs hold). Only the files of `parts`, which nobody but main.js imports, go into main.js: one file compresses better than two.
# --readable does the same without minifying, for a page to debug. The tool is esbuild, pinned below: its npm package (MIT) is downloaded once into the tools cache
# (JUI_TOOLS_CACHE, default buck-out/jui-tools in this checkout, never the home directory), checked against the registry's SHA-512, and run; the output depends on the sources and
# the pinned version only. Linux x86-64 (CI's runners and the development machines); other hosts set ESBUILD to a binary of that version.
set -euo pipefail
version="0.28.2"
integrity="4xTZr1FUmSoQW4XIWmit3tzQrUTZM+N3P0XV8xROKYF50XfI7xeO90+1bZvNwxIufQ9hDQVRJH5YhgPVF8A/HQ=="
url="https://registry.npmjs.org/@esbuild/linux-x64/-/linux-x64-$version.tgz"
parts="records_layout.js"
form=--minify
if [ "$1" = --readable ]; then form=--charset=utf8 && shift; fi
source_directory="$1" out="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
cache="${JUI_TOOLS_CACHE:-$root/buck-out/jui-tools}/esbuild-$version"

fetch() {
  local archive="$cache/package.tgz"
  mkdir -p "$cache"
  curl -fsSL --retry 5 --retry-all-errors -o "$archive" "$url"
  [ "$(openssl dgst -sha512 -binary "$archive" | base64 -w0)" = "$integrity" ] || { echo "minify: $url does not match the pinned SHA-512" >&2; rm -f "$archive"; exit 1; }
  tar -xzf "$archive" -C "$cache" package/bin/esbuild
}

if [ -z "${ESBUILD:-}" ]; then
  [ -x "$cache/package/bin/esbuild" ] || fetch
  ESBUILD="$cache/package/bin/esbuild"
fi
[ "$("$ESBUILD" --version)" = "$version" ] || { echo "minify: $ESBUILD is not version $version" >&2; exit 1; }
mkdir -p "$out"
options=("$form" --format=esm --target=es2022 --legal-comments=none --log-level=warning)
names_file="$source_directory/own_names.txt"
mangle_dir=""
if [ "$form" = --minify ] && [ -s "$names_file" ]; then
  mangle_dir="$(mktemp -d)"
  trap 'rm -rf "$mangle_dir"' EXIT
  mangle_cache="$mangle_dir/mangle.json"
  awk '{ printf "%s\"%s\":\"%s\"", NR == 1 ? "{" : ",", $1, $2 } END { print "}" }' "$names_file" > "$mangle_cache"
  pattern="^($(cut -d' ' -f1 "$names_file" | paste -sd'|' -))$"
  options+=("--mangle-props=$pattern" "--mangle-cache=$mangle_cache")
fi
inside=()
[ ! -f "$source_directory/main.js" ] || read -r -a inside <<< "$parts"
outside=()
has_main=0
for file in "$source_directory"/*.js; do
  name="$(basename "$file")"
  if [[ " ${inside[*]} " != *" $name "* ]]; then
    if [ "$name" = main.js ]; then has_main=1; else outside+=("$name"); fi
  fi
done
if [ "${#outside[@]}" -gt 0 ]; then
  mapfile -t outside < <(printf '%s\n' "${outside[@]}" | LC_ALL=C sort)
fi
if [ "$has_main" -eq 1 ]; then
  kept=()
  for other in "${outside[@]}"; do kept+=("--external:./$other"); done
  "$ESBUILD" "${options[@]}" --bundle "${kept[@]}" --outfile="$out/main.js" "$source_directory/main.js"
fi
if [ "${#outside[@]}" -gt 0 ]; then
  others=()
  for name in "${outside[@]}"; do others+=("$source_directory/$name"); done
  "$ESBUILD" "${options[@]}" --outdir="$out" "${others[@]}"
fi
