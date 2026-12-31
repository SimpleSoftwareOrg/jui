#!/usr/bin/env bash
# tools/packages/release_check.sh DIR [JS]: the web release in DIR (tools/packages/release.sh) is whole: every window of manifest.json but the
# core's has its file there, `regex` too, which every app needs (docs/packages.md), and each file is the one whose SHA-256 the manifest
# names, in full and in the file's name. With JS, the
# directory of the driver's scripts: every script that one of them loads is there, those too that only some pages need (`pictures.js` with the
# first Image). Prints each fault; exit 1 with one.
set -euo pipefail
export LC_ALL=C
release="${1:?give the release directory}"
manifest="$release/manifest.json"
[ -f "$manifest" ] || { echo "release: $manifest is missing" >&2; exit 1; }
failed=0
fault() { echo "release: $1" >&2; failed=1; }
names="$(jq -r '([.layout.windows[].name | select(. != "core")] + ["regex"]) | unique[]' "$manifest")"
while read -r name; do
  file="$(jq -r --arg name "$name" '.packages[$name] // ""' "$manifest")"
  digest="$(jq -r --arg name "$name" '.sha256[$name] // ""' "$manifest")"
  if [ -z "$file" ] || [ -z "$digest" ]; then fault "$name is not in the manifest"; continue; fi
  if ! jq -e --arg name "$name" 'any(.catalogs[]; .package == $name)' "$manifest" > /dev/null; then fault "no catalog of the manifest loads $name"; fi
  if [ ! -f "$release/$file" ]; then fault "$file is missing"; continue; fi
  found="$(sha256sum "$release/$file" | cut -d ' ' -f 1)"
  [ "$found" = "$digest" ] || fault "$file is not the one of the manifest: SHA-256 $found, not $digest"
  [ "$file" = "$name.${digest:0:12}.wasm" ] || fault "$file does not carry its hash in its name"
done <<< "$names"
if [ -n "${2:-}" ]; then
  while read -r script; do
    [ -f "$2/$script" ] || fault "the script $script is missing"
  done < <({ echo main.js; cat "$2"/*.js | grep -oE "(\./|[\"'])[a-z0-9_]+\.js" | grep -oE '[a-z0-9_]+\.js'; } | sort -u)
fi
exit "$failed"
