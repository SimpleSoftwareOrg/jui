#!/usr/bin/env bash
# tools/web/minify.sh SRC OUT: minifies every .js file of the directory SRC into OUT (same names, one file each, ES modules, no bundling, so the
# worker and import URLs hold). The tool is esbuild, pinned below: its npm package (MIT) is downloaded once into the tools cache
# (JUI_TOOLS_CACHE, default buck-out/jui-tools in this checkout, never the home directory), checked against the registry's SHA-512, and run; the output depends on the sources and
# the pinned version only. Linux x86-64 (CI's runners and the development machines); other hosts set ESBUILD to a binary of that version.
set -euo pipefail
version="0.28.2"
integrity="4xTZr1FUmSoQW4XIWmit3tzQrUTZM+N3P0XV8xROKYF50XfI7xeO90+1bZvNwxIufQ9hDQVRJH5YhgPVF8A/HQ=="
url="https://registry.npmjs.org/@esbuild/linux-x64/-/linux-x64-$version.tgz"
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
for file in "$source_directory"/*.js; do
  "$ESBUILD" --minify --format=esm --target=es2022 --legal-comments=none --log-level=warning < "$file" > "$out/$(basename "$file")"
done
