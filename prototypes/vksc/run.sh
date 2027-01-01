#!/usr/bin/env bash
# Rebuilds hello_sc (shaders -> pipeline JSON + SPIR-V -> offline pipeline cache -> C program)
# and runs it: Vulkan SC loader -> SC validation layer -> SC emulation ICD -> Vulkan loader -> lavapipe.
#   VALIDATION=0 ./run.sh    run without the Vulkan SC validation layer
#   NAGA=1 ./run.sh          compute shader from WGSL via naga (hello/shaders/fill.wgsl) instead of glslang
#   NAGA=1 NAGA_COMPUTE=fill_atomic.wgsl ./run.sh   another WGSL compute shader from hello/shaders
#   NAGA_GFX=1 ./run.sh      vertex+fragment shaders from WGSL via naga (tri_vert.wgsl, tri_frag.wgsl)
set -euo pipefail
#   NAGA_BIN=/path/to/naga   the naga 31 to use (default: naga on PATH)
R="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$R/env.sh"
H=$R/hello
O=$W/build/hello
PC=$O/pc
NAGA_BIN=${NAGA_BIN:-naga}
mkdir -p "$PC"
rm -f "$PC"/*.spv "$PC"/*.json

t0=$(date +%s.%N)
cp "$H"/pipelines/*.json "$PC"/
for s in tri.vert tri.frag fill.comp; do
  glslangValidator -V --target-env vulkan1.2 -o "$PC/$s.spv" "$H/shaders/$s" > /dev/null 2>&1 \
    || glslangValidator -V --target-env vulkan1.2 -o "$PC/$s.spv" "$H/shaders/$s"
done
if [ "${NAGA:-0}" = 1 ]; then
  src=${NAGA_COMPUTE:-fill.wgsl}
  "$NAGA_BIN" "$H/shaders/$src" "$PC/fill.comp.spv" > /dev/null
  echo "compute shader: naga $("$NAGA_BIN" --version) from $src"
else
  echo "compute shader: glslang from fill.comp"
fi
if [ "${NAGA_GFX:-0}" = 1 ]; then
  "$NAGA_BIN" ${NAGA_FLAGS:-} "$H/shaders/tri_vert.wgsl" "$PC/tri.vert.spv" > /dev/null
  "$NAGA_BIN" "$H/shaders/tri_frag.wgsl" "$PC/tri.frag.spv" > /dev/null
  echo "graphics shaders: naga from tri_vert.wgsl, tri_frag.wgsl"
else
  echo "graphics shaders: glslang from tri.vert, tri.frag"
fi
t1=$(date +%s.%N)
pcconvk --path "$PC" --out "$O/pipeline_cache.bin" --level warning
pcconvk --path "$PC" --out "$O/pipeline_cache.h" --hex-bytes --level warning
t2=$(date +%s.%N)
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic \
   -I "$W/src/VulkanSC-Headers/include" -I "$O" \
   "$H/hello_sc.c" -o "$O/hello_sc" -L "$W/install/lib" -lvulkansc -Wl,-rpath,"$W/install/lib"
t3=$(date +%s.%N)

if [ "${VALIDATION:-1}" = 1 ]; then
  export VK_LOADER_LAYERS_ENABLE=VK_LAYER_KHRONOS_validation
  echo "validation layer: VK_LAYER_KHRONOS_validation (Vulkan SC)"
fi
set +e
(cd "$O" && ./hello_sc "$O/hello_sc.ppm")
rc=$?
set -e
t4=$(date +%s.%N)
awk -v t0="$t0" -v t1="$t1" -v t2="$t2" -v t3="$t3" -v t4="$t4" 'BEGIN {
  printf "timing: shaders %.2fs, pipeline cache %.2fs, C compile %.2fs, run %.2fs, total %.2fs\n",
    t1 - t0, t2 - t1, t3 - t2, t4 - t3, t4 - t0
}'
node --input-type=module - "$R/../../tools/scenario/js/png.mjs" "$O/hello_sc.ppm" "$O/hello_sc.png" << 'PICTURE' &&
import { readFileSync, writeFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';
const [tools, from, to] = process.argv.slice(2);
const { readPpm, encodePng } = await import(pathToFileURL(tools).href);
writeFileSync(to, encodePng(readPpm(readFileSync(from))));
PICTURE
  echo "png: $O/hello_sc.png"
exit $rc
