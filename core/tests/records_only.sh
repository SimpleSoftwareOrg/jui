#!/usr/bin/env bash
# core/tests/records_only.sh [LISTING...]: the render binary and every component package read binary records only (#95). Fails when
#   - the build graph of the render core (//core:core, the web module //platform/web:jui) or of a package (//core/components/...) reaches a target of the
#     protocol lane's JSON side (//protocol/...) or any target with "json" in its name, or
#   - a built render binary named in a Buck2 --show-full-output LISTING (jui//platform/web:jui, jui//core:core) has a
#     symbol with "json" in its name (llvm-nm of the gate's pinned LLVM; strings such as a catalog id ending in .json are data, not code).
# BUCK2 as for .github/ci/build.sh. Run from the repository root.
set -euo pipefail
buck2="${BUCK2:-gate/tools/buck2}"
flags=(--config-file .github/ci/local.buckconfig)
roots='deps(//core:core) + deps(//platform/web:jui) + deps(//core/components/...)'
found="$("$buck2" uquery "${flags[@]}" "$roots" 2> /dev/null | grep -E '^(jui)?//protocol/|json' -i || true)"
if [ -n "$found" ]; then
  echo "records_only: the render core or a package depends on JSON code:" >&2
  echo "$found" >&2
  exit 1
fi
count=0
nm=""
if [ "$#" -gt 0 ]; then
  llvm="$("$buck2" build "${flags[@]}" --target-platforms prelude//platforms:default --show-full-output toolchains//:llvm 2> /dev/null \
    | awk '$1 == "toolchains//:llvm" { print $2 }')"
  nm="$llvm/bin/llvm-nm"
  [ -x "$nm" ] || { echo "records_only: no llvm-nm" >&2; exit 1; }
fi
for listing in "$@"; do
  while read -r label path; do
    case "$label" in jui//platform/web:jui | jui//core:core) ;; *) continue ;; esac
    [ -f "$path" ] || continue
    symbols="$("$nm" "$path" 2> /dev/null | awk '{ print $NF }' | grep -i json || true)"
    if [ -n "$symbols" ]; then
      echo "records_only: $label holds JSON symbols:" >&2
      echo "$symbols" >&2
      exit 1
    fi
    count=$((count + 1))
  done < "$listing"
done
echo "records_only: no JSON code in the render core or a package ($count binaries scanned)"
