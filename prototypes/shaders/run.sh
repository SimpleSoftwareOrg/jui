#!/usr/bin/env bash
# Validate every pass with naga, emit SPIR-V per entry point, build the host, run all tests on lavapipe only.
#   PROTOTYPE_CACHE   where naga, Cargo's home and its target go (default: .cache beside this script, ignored by git)
#   FUZZ_SCENES       random scenes the fuzz test compares (default 1000)
#   JOBS              parallel jobs of cargo (default 8)
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
cache="${PROTOTYPE_CACHE:-$here/.cache}"
naga="$cache/tools/bin/naga"
export CARGO_HOME="$cache/cargo-home"
export CARGO_TARGET_DIR="$cache/target"
lavapipe="$(ls /usr/share/vulkan/icd.d/lvp_icd*.json 2> /dev/null | head -n 1)"
[ -n "$lavapipe" ] || { echo "run.sh: no lavapipe ICD in /usr/share/vulkan/icd.d (install mesa-vulkan-drivers)" >&2; exit 1; }
export VK_ICD_FILENAMES="$lavapipe"
export VK_DRIVER_FILES="$VK_ICD_FILENAMES"
fuzz_scenes="${FUZZ_SCENES:-1000}"
jobs="${JOBS:-8}"
export PATH="$HOME/.cargo/bin:$PATH"

if [ ! -x "$naga" ]; then
    cargo install naga-cli@31.0.1 --locked --root "$cache/tools" -j "$jobs"
fi

if [ "${REGENERATE_FONT:-0}" = 1 ]; then
    cc -O2 -o "$cache/gen_font" "$here/tools/gen_font.c" -lm
    "$cache/gen_font" /usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf "$here/font.wgsl"
    python3 "$here/tools/gen_contrast.py" "$here/common.wgsl"
fi

wgsl_dir="$here/out/wgsl"
spv_dir="$here/out/spv"
rm -rf "$wgsl_dir" "$spv_dir"
mkdir -p "$wgsl_dir" "$spv_dir"

assemble() {
    local pass="$1"; shift
    cat "$@" > "$wgsl_dir/$pass.wgsl"
}

cd "$here"
assemble layout common.wgsl layout.wgsl
assemble emit common.wgsl emit.wgsl
assemble bin common.wgsl bin.wgsl
assemble check common.wgsl check.wgsl
assemble hit common.wgsl hit.wgsl
assemble raster common.wgsl font.wgsl raster.wgsl

echo "== naga validation"
for pass in layout emit bin check hit raster; do
    printf '%-8s ' "$pass"
    "$naga" "$wgsl_dir/$pass.wgsl"
done

echo "== SPIR-V per entry point (naga, SPIR-V 1.0, index bounds policy Restrict)"
emit_spv() {
    local pass="$1" entry="$2" stage="$3"
    "$naga" --entry-point "$entry" --shader-stage "$stage" --spirv-version 1.0 \
        --index-bounds-check-policy Restrict "$wgsl_dir/$pass.wgsl" "$spv_dir/$entry.spv"
}
emit_spv layout layout_nodes compute
emit_spv emit emit_prims compute
emit_spv bin bin_tiles compute
emit_spv bin summarise_bins compute
emit_spv check check_nodes compute
emit_spv check summarise_checks compute
emit_spv hit find_targets compute
emit_spv hit fold_events compute
emit_spv raster fullscreen_vertex vert
emit_spv raster shade_pixel frag
python3 "$here/tools/spv_caps.py" "$spv_dir"/*.spv

echo "== build host"
(cd "$here/host" && cargo build --release -j "$jobs" --quiet)

echo "== run on lavapipe ($VK_ICD_FILENAMES)"
"$CARGO_TARGET_DIR/release/simple-ui-host" "$here" "$fuzz_scenes"
