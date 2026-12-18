#!/usr/bin/env bash
# render/shaders/check.sh: quad.wgsl is the one shader source. naga (NAGA, pinned to naga-cli 31.0.1) turns it into quad.spv, which is
# committed; this script rebuilds it, and fails when the committed file differs or when spirv-val (SPIRV_VAL, optional) rejects it.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
naga="${NAGA:-naga}"
version="$("$naga" --version)"
[ "${version#naga }" = "31.0.1" ] || { echo "check: need naga 31.0.1, found '$version'" >&2; exit 2; }
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
"$naga" "$here/quad.wgsl" "$work/quad.spv" > /dev/null
if ! cmp -s "$work/quad.spv" "$here/quad.spv"; then
  echo "check: render/shaders/quad.spv is not what naga makes of quad.wgsl; run: $naga render/shaders/quad.wgsl render/shaders/quad.spv" >&2
  exit 1
fi
if [ -n "${SPIRV_VAL:-}" ]; then "$SPIRV_VAL" --target-env vulkan1.2 "$here/quad.spv"; fi
echo "check: quad.spv ($(wc -c < "$here/quad.spv") bytes, sha256 $(sha256sum "$here/quad.spv" | cut -c1-16)) is naga's output of quad.wgsl"
