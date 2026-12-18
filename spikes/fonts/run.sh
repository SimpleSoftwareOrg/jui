#!/usr/bin/env bash
# Reproduces every number in docs/spikes/platform-fonts.md.
#   JUI_FONTS_CACHE  an empty scratch directory outside the repo (sources, fonts, venv, Chrome profile, results)
#   LUI_ROOT         optional: the lui/ directory of a simple-business checkout (private, read only); adds the
#                    MSDF reference built by LUI's lui-fontc exactly as spikes/lui/run.sh does
#   JUI_FONTS_CDN    optional: 1 also fetches the public CDN stylesheets and font files to record sizes and headers
#   CHROME           optional: the Chrome binary (default google-chrome); it runs headless with the GPU disabled
set -euo pipefail

spike_dir=$(cd "$(dirname "$0")" && pwd)
repo_dir=$(cd "$spike_dir/../.." && pwd)
cache_dir=${JUI_FONTS_CACHE:?set JUI_FONTS_CACHE to an empty scratch directory outside the repo}
mkdir -p "$cache_dir/src" "$cache_dir/fonts" "$cache_dir/out" "$cache_dir/web" "$cache_dir/bin"
export UV_CACHE_DIR=$cache_dir/uv-cache CARGO_TARGET_DIR=$cache_dir/target CARGO_BUILD_JOBS=${CARGO_BUILD_JOBS:-8}
out=$cache_dir/out

stb_commit=21866938dc8288aec83f31bb02e655a0d3847cd7
if [ "$(git -C "$cache_dir/src/stb" rev-parse -q --verify HEAD 2>/dev/null || true)" != "$stb_commit" ]; then
    rm -rf "$cache_dir/src/stb"
    git init -q "$cache_dir/src/stb"
    git -C "$cache_dir/src/stb" remote add origin https://github.com/nothings/stb
    git -C "$cache_dir/src/stb" fetch -q --depth 1 origin "$stb_commit"
    git -C "$cache_dir/src/stb" checkout -q FETCH_HEAD
fi
[ "$(git -C "$cache_dir/src/stb" rev-parse HEAD)" = "$stb_commit" ]

checked() {
    echo "$2  $1" | sha256sum -c --quiet - > /dev/null 2>&1
}
fetch_font() {
    local path=$cache_dir/fonts/$1
    checked "$path" "$3" || curl -fsSL -o "$path" "$2"
    checked "$path" "$3" || { echo "sha256 mismatch: $path" >&2; exit 1; }
}
fetch_googlesource() {
    local path=$cache_dir/fonts/$1
    checked "$path" "$3" || curl -fsSL "$2?format=TEXT" | base64 -d > "$path"
    checked "$path" "$3" || { echo "sha256 mismatch: $path" >&2; exit 1; }
}
noto=https://raw.githubusercontent.com/notofonts/notofonts.github.io/3a2262c1710440df154ef613c8d7a206c51035d8/fonts/NotoSans
roboto=https://android.googlesource.com/platform/external/roboto-fonts/+/5d982bb4526f3e8a438a776619c060e1daf2f18f
fetch_font NotoSans-Regular-unhinted.ttf "$noto/unhinted/ttf/NotoSans-Regular.ttf" \
    f3961a9cde016d41a4879aecda1474d3a36d6bf54fa0e4643de029cc2248b0e8
fetch_googlesource Roboto-Regular.ttf "$roboto/Roboto-Regular.ttf" \
    9ca9debb09459bf4e3e7f826f5cd0f35f253902b85684921fce2ba3f28dd0f50
fetch_googlesource RobotoStatic-Regular.ttf "$roboto/RobotoStatic-Regular.ttf" \
    06cba01eb71ea5cbd3a7df498910624db68953beead4be18fd91f8ec7dc72351
fetch_font AdwaitaSans-Regular.ttf \
    https://gitlab.gnome.org/GNOME/adwaita-fonts/-/raw/301f8351840087c0bcd5f3f97aae37b3734b8648/sans/AdwaitaSans-Regular.ttf \
    8381c33b9a44f066f2b99dba3d416a2342891e28c956a35dfd8d16ee2987e6d4
fetch_font fonts-cantarell_0.303.1-4_all.deb \
    http://deb.debian.org/debian/pool/main/f/fonts-cantarell/fonts-cantarell_0.303.1-4_all.deb \
    21f8160696cd2b51ac104e735fd63d0e2245cd84cf75f17919f1425dce4ea258

if [ ! -x "$cache_dir/venv/bin/python" ]; then
    uv venv -q --python 3.12 "$cache_dir/venv"
fi
uv pip install -q --python "$cache_dir/venv/bin/python" fonttools==4.69.1 brotli==1.2.1 pillow==12.0.0
python=("$cache_dir/venv/bin/python" -I "$spike_dir/fonts.py")

"${python[@]}" deb-member "$cache_dir/fonts/fonts-cantarell_0.303.1-4_all.deb" \
    ./usr/share/fonts/opentype/cantarell/Cantarell-VF.otf "$cache_dir/fonts/Cantarell-VF.otf"
"${python[@]}" chunks "$cache_dir"

cflags=(-std=c11 -O2 -Wall -Wextra -Werror -I "$spike_dir" -isystem "$cache_dir/src/stb")
clang "${cflags[@]}" "$spike_dir/quality.c" "$spike_dir/sdf.c" -lm -o "$cache_dir/bin/quality"
clang "${cflags[@]}" -Wno-unused-function "$spike_dir/probe.c" -lm -o "$cache_dir/bin/probe"
clang "${cflags[@]}" "$spike_dir/fc_time.c" -l:libfontconfig.so.1 -o "$cache_dir/bin/fc_time"
ln -sf "$(command -v ld.lld)" "$cache_dir/bin/wasm-ld"
PATH=$cache_dir/bin:$PATH clang --target=wasm32 -std=c11 -O2 -ffreestanding -nostdlib -mbulk-memory \
    -Wall -Wextra -Werror -Wno-unused-function -I "$spike_dir" -isystem "$cache_dir/src/stb" \
    -Wl,--no-entry -Wl,--strip-all -Wl,--gc-sections -Wl,-z,stack-size=65536 \
    "$spike_dir/web/text_wasm.c" "$spike_dir/sdf.c" -o "$cache_dir/web/text.wasm"
PATH=$cache_dir/bin:$PATH clang --target=wasm32 -std=c11 -Oz -flto -ffreestanding -nostdlib -mbulk-memory \
    -Wall -Wextra -Werror -I "$spike_dir" -Wl,--no-entry -Wl,--strip-all -Wl,--gc-sections \
    -Wl,--export=sdf_build "$spike_dir/sdf.c" -o "$cache_dir/web/sdf-only.wasm"
cp "$spike_dir/web/index.html" "$spike_dir/web/main.js" "$spike_dir/web/worker.js" "$cache_dir/web/"
cp "$cache_dir/fonts/noto-subset.ttf" "$cache_dir/web/"
"${python[@]}" sizes "$cache_dir/web/text.wasm" "$cache_dir/web/sdf-only.wasm" "$spike_dir/web/worker.js" \
    "$spike_dir/web/main.js" > "$out/sizes.json"

{
    for pattern in sans-serif sans-serif:lang=bg sans-serif:lang=el sans-serif:lang=ja system-ui serif monospace emoji; do
        printf '%s\t%s\n' "$pattern" "$(fc-match --format '%{family[0]}\t%{file}\t%{fontformat}\t%{variable}' "$pattern")"
    done
    echo "installed font faces by format:"
    fc-list --format '%{fontformat}\n' | sort | uniq -c
} | sed 's|\t/[^\t]*/|\t|' > "$out/fontconfig.txt"
"$cache_dir/bin/fc_time" sans-serif > "$out/fontconfig-time.json"
system_sans=$(fc-match --format '%{file}' sans-serif)
system_mono=$(fc-match --format '%{file}' monospace)
system_cff=$(fc-list --format '%{file}\n' :fontformat=CFF | sort | head -n 1)
{
    printf 'fc-match sans-serif\t%s\n' "$system_sans"
    printf 'fc-match monospace\t%s\n' "$system_mono"
    [ -n "$system_cff" ] && printf 'installed CFF\t%s\n' "$system_cff"
    printf 'Noto Sans unhinted\t%s\n' "$cache_dir/fonts/NotoSans-Regular-unhinted.ttf"
    printf 'Android Roboto (variable)\t%s\n' "$cache_dir/fonts/Roboto-Regular.ttf"
    printf 'Android RobotoStatic\t%s\n' "$cache_dir/fonts/RobotoStatic-Regular.ttf"
    printf 'GNOME Adwaita Sans\t%s\n' "$cache_dir/fonts/AdwaitaSans-Regular.ttf"
    printf 'Debian Cantarell\t%s\n' "$cache_dir/fonts/Cantarell-VF.otf"
} > "$out/probe-list.tsv"
"${python[@]}" probe-tables "$out/probe-list.tsv" "$out/tables.json"
probe_arguments=()
while IFS=$'\t' read -r label path; do probe_arguments+=("$label" "$path"); done < "$out/probe-list.tsv"
"$cache_dir/bin/probe" "${probe_arguments[@]}" > "$out/probe.jsonl"

timeout 300 node "$spike_dir/chrome_run.mjs" "$cache_dir/web" index.html "$cache_dir/chrome-profile" "$out/web.json"
"${python[@]}" cells "$out/web.json" JuiNoto "$out/cells-noto"
"${python[@]}" cells "$out/web.json" JuiNoto-geometricPrecision "$out/cells-noto-precise"
"${python[@]}" cells "$out/web.json" system-ui "$out/cells-system"

msdf=()
if [ -n "${LUI_ROOT:-}" ]; then
    fontc=$cache_dir/lui-fontc
    rm -rf "$fontc"
    mkdir -p "$fontc"
    cp -r "$LUI_ROOT/engine/lui-fontc/src" "$fontc/"
    cp "$repo_dir/spikes/lui/lui-fontc.Cargo.toml" "$fontc/Cargo.toml"
    lui_python=("$cache_dir/venv/bin/python" -I "$repo_dir/spikes/lui/measure.py")
    "${lui_python[@]}" patch-charset "$fontc/src/charset.rs"
    (cd "$fontc" && cargo build -q --release --bin lui-fontc)
    start=$(date +%s.%N)
    "$CARGO_TARGET_DIR/release/lui-fontc" --font "$cache_dir/fonts/noto-subset.ttf" --out "$out/msdf-noto-32-4" \
        --charset latin-cyrillic --glyph-px 32 --px-range 4 2> "$out/msdf-noto-32-4.log"
    end=$(date +%s.%N)
    printf '{"seconds": %s}\n' "$(echo "$end $start" | awk '{print $1 - $2}')" > "$out/msdf-time.json"
    "${lui_python[@]}" prepare "$out/msdf-noto-32-4" MSDF_32/4
    msdf=("$out/msdf-noto-32-4-fixed")
fi

mkdir -p "$out/noto" "$out/noto-precise" "$out/system"
"$cache_dir/bin/quality" "$cache_dir/fonts/noto-subset.ttf" "$out/cells-noto" "$out/noto" "${msdf[@]}" \
    > "$out/quality-noto.jsonl"
"$cache_dir/bin/quality" "$cache_dir/fonts/noto-subset.ttf" "$out/cells-noto-precise" "$out/noto-precise" \
    "${msdf[@]}" > "$out/quality-noto-precise.jsonl"
"$cache_dir/bin/quality" "$system_sans" "$out/cells-system" "$out/system" > "$out/quality-system.jsonl"

if [ "${JUI_FONTS_CDN:-}" = 1 ]; then
    "${python[@]}" cdn "$out/cdn.json"
fi

"${python[@]}" report "$cache_dir" "$repo_dir/docs/spikes/fonts"
