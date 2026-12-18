#!/usr/bin/env bash
# Reproduces every number in docs/spikes/lui-reuse.md.
#   LUI_ROOT        the lui/ directory of a simple-business checkout (private; read only)
#   JUI_LUI_CACHE   an empty scratch directory outside the repo
#   NAGA            optional naga CLI; validates quad_msdf.wgsl when set
set -euo pipefail

spike_dir=$(cd "$(dirname "$0")" && pwd)
repo_dir=$(cd "$spike_dir/../.." && pwd)
lui_root=${LUI_ROOT:?set LUI_ROOT to the lui/ directory of a simple-business checkout}
cache_dir=${JUI_LUI_CACHE:?set JUI_LUI_CACHE to an empty scratch directory outside the repo}
mkdir -p "$cache_dir/src" "$cache_dir/fonts" "$cache_dir/out"
export UV_CACHE_DIR=$cache_dir/uv-cache CARGO_TARGET_DIR=$cache_dir/target CARGO_BUILD_JOBS=${CARGO_BUILD_JOBS:-8}

stb_commit=21866938dc8288aec83f31bb02e655a0d3847cd7
if [ "$(git -C "$cache_dir/src/stb" rev-parse -q --verify HEAD 2>/dev/null || true)" != "$stb_commit" ]; then
    rm -rf "$cache_dir/src/stb"
    git init -q "$cache_dir/src/stb"
    git -C "$cache_dir/src/stb" remote add origin https://github.com/nothings/stb
    git -C "$cache_dir/src/stb" fetch -q --depth 1 origin "$stb_commit"
    git -C "$cache_dir/src/stb" checkout -q FETCH_HEAD
fi
[ "$(git -C "$cache_dir/src/stb" rev-parse HEAD)" = "$stb_commit" ]

noto=https://raw.githubusercontent.com/notofonts/notofonts.github.io/3a2262c1710440df154ef613c8d7a206c51035d8/fonts/NotoSans
fetch_font() {
    local path=$cache_dir/fonts/$1
    if [ ! -f "$path" ] || ! echo "$3  $path" | sha256sum -c --quiet - 2>/dev/null; then
        curl -fsSL -o "$path" "$2"
    fi
    echo "$3  $path" | sha256sum -c --quiet -
}
fetch_font NotoSans-Regular-unhinted.ttf "$noto/unhinted/ttf/NotoSans-Regular.ttf" \
    f3961a9cde016d41a4879aecda1474d3a36d6bf54fa0e4643de029cc2248b0e8
fetch_font Inter-4.1.zip https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip \
    9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e

if [ ! -x "$cache_dir/venv/bin/python" ]; then
    uv venv -q --python 3.12 "$cache_dir/venv"
fi
uv pip install -q --python "$cache_dir/venv/bin/python" fonttools==4.69.1 brotli==1.2.1 pillow==12.0.0
python=("$cache_dir/venv/bin/python" -I "$spike_dir/measure.py")

"${python[@]}" subset "$cache_dir"

fontc=$cache_dir/lui-fontc
rm -rf "$fontc"
mkdir -p "$fontc"
cp -r "$lui_root/engine/lui-fontc/src" "$fontc/"
cp "$spike_dir/lui-fontc.Cargo.toml" "$fontc/Cargo.toml"
"${python[@]}" patch-charset "$fontc/src/charset.rs"
(cd "$fontc" && cargo build -q --release --bin lui-fontc)
lui_commit=$(git -C "$lui_root" log -1 --format=%H -- engine/lui-fontc 2>/dev/null || echo unknown)
echo "$lui_commit" > "$cache_dir/out/lui-fontc-commit.txt"

variants=()
for font in noto inter; do
    for setting in 32:4 24:3 16:2; do
        glyph_px=${setting%:*}
        px_range=${setting#*:}
        out=$cache_dir/out/msdf-$font-$glyph_px-$px_range
        start=$(date +%s.%N)
        "$CARGO_TARGET_DIR/release/lui-fontc" --font "$cache_dir/fonts/$font-subset.ttf" --out "$out" \
            --charset latin-cyrillic --glyph-px "$glyph_px" --px-range "$px_range" 2> "$out.log"
        end=$(date +%s.%N)
        echo "$start $end" > "$out.time"
        "${python[@]}" prepare "$out" "MSDF_${glyph_px}/${px_range}"
        if [ "$font" = noto ] && [ "$glyph_px" = 32 ]; then variants+=("$out" "$out-fixed"); fi
        if [ "$font" = noto ] && [ "$glyph_px" = 16 ]; then variants+=("$out-fixed"); fi
    done
done

clang -std=c11 -O2 -Wall -Wextra -Werror -I "$cache_dir/src/stb" "$spike_dir/compare.c" -lm -o "$cache_dir/out/compare"
"$cache_dir/out/compare" "$cache_dir/fonts/noto-subset.ttf" "$cache_dir/out" "${variants[@]}" \
    > "$cache_dir/out/compare-noto.jsonl"
mkdir -p "$cache_dir/out/inter"
"$cache_dir/out/compare" "$cache_dir/fonts/inter-subset.ttf" "$cache_dir/out/inter" > "$cache_dir/out/compare-inter.jsonl"

llvm_bin=$(dirname "$(readlink -f "$(command -v clang)")")
clang -Os -flto -ffunction-sections -fdata-sections -fPIC -fvisibility=hidden -I "$cache_dir/src/stb" \
    -c "$spike_dir/png_decoder.c" -o "$cache_dir/out/png_decoder.o"
clang -shared -nostdlib -flto -Wl,--gc-sections "$cache_dir/out/png_decoder.o" -o "$cache_dir/out/png_decoder.so"
"$llvm_bin/llvm-strip" --strip-all "$cache_dir/out/png_decoder.so"
"$llvm_bin/llvm-size" "$cache_dir/out/png_decoder.so" | tail -1 | awk '{print $1}' > "$cache_dir/out/png-decoder-text.txt"

if [ -n "${NAGA:-}" ]; then
    "$NAGA" "$spike_dir/quad_msdf.wgsl" "$cache_dir/out/quad_msdf.spv" > /dev/null
    "$NAGA" --version > "$cache_dir/out/naga-version.txt"
fi

"${python[@]}" report "$cache_dir" "$repo_dir/docs/spikes/lui"
