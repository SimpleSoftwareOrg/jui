#!/usr/bin/env bash
# tools/sdk/check.sh: core/sdk/sdk.h is what tools/sdk/gen.sh makes of core/sdk/sdk.tsv. Exit 0: it is; 1: it is not (the diff follows).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$here/../.."
if "$here/gen.sh" "$root/core/sdk/sdk.tsv" | diff -u "$root/core/sdk/sdk.h" -; then
  echo "sdk: core/sdk/sdk.h matches its table"
else
  echo "sdk: core/sdk/sdk.h differs from tools/sdk/gen.sh core/sdk/sdk.tsv; regenerate it" >&2
  exit 1
fi
