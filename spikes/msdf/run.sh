#!/usr/bin/env bash
# Reproduces every number in docs/spikes/msdf-client.md.
#   JUI_MSDF_CACHE  an empty scratch directory outside the repo
#   LUI_ROOT        the lui/ directory of a simple-business checkout (private; read only), for the fdsm reference atlas
set -euo pipefail

spike_dir=$(cd "$(dirname "$0")" && pwd)
repo_dir=$(cd "$spike_dir/../.." && pwd)
cache_dir=${JUI_MSDF_CACHE:?set JUI_MSDF_CACHE to an empty scratch directory outside the repo}
lui_root=${LUI_ROOT:?set LUI_ROOT to the lui/ directory of a simple-business checkout}
mkdir -p "$cache_dir/src" "$cache_dir/fonts" "$cache_dir/out" "$cache_dir/build" "$cache_dir/tmp"
cache_dir=$(cd "$cache_dir" && pwd)
export TMPDIR=$cache_dir/tmp UV_CACHE_DIR=$cache_dir/uv-cache CARGO_TARGET_DIR=$cache_dir/target
export CARGO_HOME=${CARGO_HOME:-$cache_dir/cargo-home} CARGO_BUILD_JOBS=${CARGO_BUILD_JOBS:-8}
export JUI_MSDF_CACHE=$cache_dir JUI_MSDF_REPO=$repo_dir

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
font=$cache_dir/fonts/NotoSans-Regular-unhinted.ttf
font_digest=f3961a9cde016d41a4879aecda1474d3a36d6bf54fa0e4643de029cc2248b0e8
if [ ! -f "$font" ] || ! echo "$font_digest  $font" | sha256sum -c --quiet - 2>/dev/null; then
    curl -fsSL -o "$font" "$noto/unhinted/ttf/NotoSans-Regular.ttf"
fi
echo "$font_digest  $font" | sha256sum -c --quiet -

if [ ! -x "$cache_dir/venv/bin/python" ]; then
    uv venv -q --python 3.12 "$cache_dir/venv"
fi
uv pip install -q --python "$cache_dir/venv/bin/python" fonttools==4.69.1 brotli==1.2.1 pillow==12.0.0 numpy==2.3.5
python=("$cache_dir/venv/bin/python" -I "$spike_dir/spike.py")

"${python[@]}" fonts
[ "${JUI_MSDF_UNTIL:-}" = fonts ] && exit 0

fontc=$cache_dir/lui-fontc
rm -rf "$fontc"
mkdir -p "$fontc"
cp -r "$lui_root/engine/lui-fontc/src" "$fontc/"
cp "$repo_dir/spikes/lui/lui-fontc.Cargo.toml" "$fontc/Cargo.toml"
"${python[@]}" patch-charset "$fontc/src/charset.rs"
(cd "$fontc" && cargo build -q --release --bin lui-fontc)
git -C "$lui_root" log -1 --format=%H -- engine/lui-fontc > "$cache_dir/out/lui-fontc-commit.txt" 2>/dev/null || echo unknown > "$cache_dir/out/lui-fontc-commit.txt"
lui_out=$cache_dir/out/lui-noto-32-4
"$CARGO_TARGET_DIR/release/lui-fontc" --font "$cache_dir/fonts/noto-subset.ttf" --out "$lui_out" \
    --charset latin-cyrillic --glyph-px 32 --px-range 4 2> "$lui_out.log"
"${python[@]}" lui-prepare "$lui_out"

"${python[@]}" build
[ "${JUI_MSDF_UNTIL:-}" = build ] && exit 0
"${python[@]}" measure
"${python[@]}" report "$repo_dir/docs/spikes/msdf"
