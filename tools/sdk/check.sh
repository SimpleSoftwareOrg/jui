#!/usr/bin/env bash
# tools/sdk/check.sh: core/sdk/sdk.h, core/sdk/sdk_types.h, core/sdk/sdk_abi_first.h and core/sdk/sdk_abi.h are what tools/sdk/gen.sh (parts calls and types) and tools/sdk/abi.sh make of core/sdk/sdk.tsv, and catalogs/core/BUCK :wasm exports every SDK function. Exit 0: all hold; 1: they do not.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$here/../.."
for pair in calls:sdk.h types:sdk_types.h; do
  part="${pair%%:*}"
  header="core/sdk/${pair#*:}"
  if "$here/gen.sh" "$root/core/sdk/sdk.tsv" "$part" | diff -u "$root/$header" -; then
    echo "sdk: $header matches its table"
  else
    echo "sdk: $header differs from tools/sdk/gen.sh core/sdk/sdk.tsv $part; regenerate it" >&2
    exit 1
  fi
done
for pair in first:sdk_abi_first.h rest:sdk_abi.h; do
  part="${pair%%:*}"
  header="core/sdk/${pair#*:}"
  if "$here/abi.sh" "$root/core/sdk/sdk.tsv" "$part" | diff -u "$root/$header" -; then
    echo "sdk: $header matches its table"
  else
    echo "sdk: $header differs from tools/sdk/abi.sh core/sdk/sdk.tsv $part; regenerate it" >&2
    exit 1
  fi
done
missing="$(awk -F '\t' '$1 == "fn" { print $3 }' "$root/core/sdk/sdk.tsv" | while read -r name; do grep -q "\"$name\"," "$root/catalogs/core/BUCK" || echo "$name"; done)"
if [ -n "$missing" ]; then
  echo "sdk: catalogs/core/BUCK :wasm does not export $(echo $missing)" >&2
  exit 1
fi
echo "sdk: catalogs/core/BUCK :wasm exports every SDK function"
