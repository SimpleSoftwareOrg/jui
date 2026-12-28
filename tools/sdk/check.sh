#!/usr/bin/env bash
# tools/sdk/check.sh: catalogs/sdk_short.tsv, core/sdk/sdk.h, core/sdk/sdk_types.h, core/sdk/sdk_abi_first.h and core/sdk/sdk_abi.h are what tools/sdk/short.sh, tools/sdk/gen.sh (parts calls and types) and tools/sdk/abi.sh make of core/sdk/sdk.tsv, and every SDK function is either exported by catalogs/core/BUCK :wasm or listed in catalogs/unexported.txt (no package calls it), never both, and docs/sdk.md names that list. Exit 0: all hold; 1: they do not.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$here/../.."
if "$here/short.sh" "$root/core/sdk/sdk.tsv" | diff -u "$root/catalogs/sdk_short.tsv" -; then
  echo "sdk: catalogs/sdk_short.tsv matches its table"
else
  echo "sdk: catalogs/sdk_short.tsv differs from tools/sdk/short.sh core/sdk/sdk.tsv; regenerate it" >&2
  exit 1
fi
for pair in calls:sdk.h types:sdk_types.h; do
  part="${pair%%:*}"
  header="core/sdk/${pair#*:}"
  if "$here/gen.sh" "$root/core/sdk/sdk.tsv" "$part" "$root/catalogs/sdk_short.tsv" | diff -u "$root/$header" -; then
    echo "sdk: $header matches its table"
  else
    echo "sdk: $header differs from tools/sdk/gen.sh core/sdk/sdk.tsv $part; regenerate it" >&2
    exit 1
  fi
done
for pair in first:sdk_abi_first.h rest:sdk_abi.h; do
  part="${pair%%:*}"
  header="core/sdk/${pair#*:}"
  if "$here/abi.sh" "$root/core/sdk/sdk.tsv" "$part" "$root/catalogs/sdk_short.tsv" | diff -u "$root/$header" -; then
    echo "sdk: $header matches its table"
  else
    echo "sdk: $header differs from tools/sdk/abi.sh core/sdk/sdk.tsv $part; regenerate it" >&2
    exit 1
  fi
done
functions="$(awk -F '\t' '$1 == "fn" { print $3 }' "$root/core/sdk/sdk.tsv" | LC_ALL=C sort)"
exported="$(grep -oE '^    "sdk_[a-z0-9_]+",$' "$root/catalogs/core/BUCK" | tr -d ' ",' | LC_ALL=C sort)"
if ! diff <(echo "$functions") <({ echo "$exported"; cat "$root/catalogs/unexported.txt"; } | LC_ALL=C sort) >&2; then
  echo "sdk: every SDK function (<) stands once (>): in _exports of catalogs/core/BUCK or, when no package calls it, in catalogs/unexported.txt" >&2
  exit 1
fi
if ! diff "$root/catalogs/unexported.txt" <(grep '^- \*\*Not exported on the web\*\*' "$root/docs/sdk.md" | grep -oE '`sdk_[a-z0-9_]+`' | tr -d '`') >&2; then
  echo "sdk: the line \"Not exported on the web\" of docs/sdk.md does not name the functions of catalogs/unexported.txt" >&2
  exit 1
fi
echo "sdk: catalogs/core/BUCK :wasm exports every SDK function but the $(wc -l < "$root/catalogs/unexported.txt") of catalogs/unexported.txt"
