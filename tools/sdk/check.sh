#!/usr/bin/env bash
# tools/sdk/check.sh: core/sdk/sdk.h and core/sdk/sdk_abi.h are what tools/sdk/gen.sh and tools/sdk/abi.sh make of core/sdk/sdk.tsv, and catalogs/core/BUCK :wasm exports every SDK function. Exit 0: both hold; 1: they do not.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$here/../.."
if "$here/gen.sh" "$root/core/sdk/sdk.tsv" | diff -u "$root/core/sdk/sdk.h" -; then
  echo "sdk: core/sdk/sdk.h matches its table"
else
  echo "sdk: core/sdk/sdk.h differs from tools/sdk/gen.sh core/sdk/sdk.tsv; regenerate it" >&2
  exit 1
fi
if "$here/abi.sh" "$root/core/sdk/sdk.tsv" | diff -u "$root/core/sdk/sdk_abi.h" -; then
  echo "sdk: core/sdk/sdk_abi.h matches its table"
else
  echo "sdk: core/sdk/sdk_abi.h differs from tools/sdk/abi.sh core/sdk/sdk.tsv; regenerate it" >&2
  exit 1
fi
missing="$(awk -F '\t' '$1 == "fn" { print $3 }' "$root/core/sdk/sdk.tsv" | while read -r name; do grep -q "\"$name\"," "$root/catalogs/core/BUCK" || echo "$name"; done)"
if [ -n "$missing" ]; then
  echo "sdk: catalogs/core/BUCK :wasm does not export $(echo $missing)" >&2
  exit 1
fi
echo "sdk: catalogs/core/BUCK :wasm exports every SDK function"
