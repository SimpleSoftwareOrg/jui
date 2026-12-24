#!/usr/bin/env bash
# tools/packages/release.sh WINDOWS_SH CATALOG_SH TABLE BASIC_ID OUT [NAME CATALOG WASM]...: the release directory OUT of the web
# packages (docs/packages.md "Release"): each package module copied to NAME.<first 12 hex of its SHA-256>.wasm, served immutable, and
# manifest.json, which is never cached:
#   layout               memoryBytes, memoryPages and tableSlots of the shared memory and table; windows: every window
#   supportedCatalogIds  the catalog ids the client advertises: Basic (BASIC_ID, in the core) and every package's
#   catalogs             catalog id -> {package, slot, hash}: the package slot is its window's (jui_web_package_register), the hash its catalog's;
#                        a part of the core that loads late (CATALOG is -) stands here under its own name, without a hash
#   packages, sha256     package name -> hashed file name, and -> its full SHA-256 (the loader checks it)
# Exit 1 when a package has no window or its catalog fails tools/packages/catalog.sh.
set -euo pipefail
export LC_ALL=C
windows="$1" catalog="$2" table="$3" basic="$4" out="$5"
shift 5
mkdir -p "$out"
layout="$(bash "$windows" json "$table")"
entries="[]"
while [ "$#" -ge 3 ]; do
  name="$1" source="$2" wasm="$3"
  shift 3
  digest="$(sha256sum "$wasm" | cut -d ' ' -f 1)"
  file="$name.${digest:0:12}.wasm"
  cp "$wasm" "$out/$file"
  chmod 644 "$out/$file"
  slot="$(jq -e --arg name "$name" '.windows[] | select(.name == $name) | .slot' <<< "$layout")" \
    || { echo "release: package $name has no window in $table" >&2; exit 1; }
  if [ "$source" = - ]; then model="$(jq -n --arg name "$name" '{catalogId: $name}')"; else model="$(bash "$catalog" json "$source")"; fi
  entries="$(jq -c --arg name "$name" --arg file "$file" --arg digest "$digest" --argjson slot "$slot" --argjson model "$model" \
    '. + [{name: $name, file: $file, digest: $digest, slot: $slot, id: $model.catalogId, hash: $model.hash, part: ($model.hash == null)}]' <<< "$entries")"
done
[ "$#" -eq 0 ] || { echo "release: packages come as NAME CATALOG WASM" >&2; exit 2; }
jq -n --argjson layout "$layout" --arg basic "$basic" --argjson entries "$entries" '{
  layout: {memoryBytes: $layout.memoryBytes, memoryPages: $layout.memoryPages, tableSlots: $layout.tableSlots, windows: $layout.windows},
  supportedCatalogIds: ([$basic] + ($entries | map(select(.part | not).id))),
  catalogs: ($entries | map({key: .id, value: ({package: .name, slot: .slot} + if .part then {} else {hash: .hash} end)}) | from_entries),
  packages: ($entries | map({key: .name, value: .file}) | from_entries),
  sha256: ($entries | map({key: .name, value: .digest}) | from_entries)}' > "$out/manifest.json"
