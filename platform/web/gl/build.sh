#!/usr/bin/env bash
# platform/web/gl/build.sh [--check]: quad.glsl, the WebGL2 form of render/shaders/quad.wgsl for the fallback backend (platform/web/js/gl.js,
# #73). naga 31.0.1 (NAGA) writes GLSL ES 3.00 of the two entry points, unused code dropped and without its coordinate flip; the fragment
# stage then reads the pixel from the top (jui_height - gl_FragCoord.y), as WGSL's position does. One file, the vertex stage first.
# --check fails when the committed quad.glsl is not what this makes.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
naga="${NAGA:-naga}"
version="$("$naga" --version)"
[ "${version#naga }" = "31.0.1" ] || { echo "gl: need naga 31.0.1, found '$version'" >&2; exit 2; }
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
source="$here/../../../render/shaders/quad.wgsl"
flags=(--compact --keep-coordinate-space --profile es300)
"$naga" "${flags[@]}" --entry-point quad_vertex --shader-stage vert "$source" "$work/quad.vert" > /dev/null
"$naga" "${flags[@]}" --entry-point quad_fragment --shader-stage frag "$source" "$work/quad.frag" > /dev/null
grep -q 'Varyings(gl_FragCoord,' "$work/quad.frag" || { echo "gl: naga's fragment stage no longer builds Varyings from gl_FragCoord" >&2; exit 1; }
sed -e 's/Varyings(gl_FragCoord,/Varyings(vec4(gl_FragCoord.x, jui_height - gl_FragCoord.y, gl_FragCoord.zw),/' \
  -e 's/^\(uniform highp sampler2D .*\)$/\1\nuniform float jui_height;/' "$work/quad.frag" > "$work/quad.flipped"
cat "$work/quad.vert" "$work/quad.flipped" > "$work/quad.glsl"
if [ "${1:-}" = --check ]; then
  cmp -s "$work/quad.glsl" "$here/quad.glsl" || { echo "gl: platform/web/gl/quad.glsl is not current; run platform/web/gl/build.sh" >&2; exit 1; }
  echo "gl: quad.glsl ($(wc -c < "$here/quad.glsl") bytes) is current"
else
  cp "$work/quad.glsl" "$here/quad.glsl"
fi
