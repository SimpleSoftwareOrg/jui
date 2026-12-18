#!/usr/bin/env bash
set -euo pipefail

spike_dir=$(cd "$(dirname "$0")" && pwd)
cache_dir=${JUI_TEXT_CACHE:?set JUI_TEXT_CACHE to an empty scratch directory outside the repo}
export JUI_TEXT_CACHE=$cache_dir
export JUI_TEXT_JOBS=${JUI_TEXT_JOBS:-8}
export UV_CACHE_DIR=$cache_dir/uv-cache
mkdir -p "$cache_dir/src" "$cache_dir/fonts"

fetch_git() {
    local name=$1 url=$2 ref=$3 commit=$4 directory=$cache_dir/src/$1
    if [ ! -d "$directory/.git" ]; then
        git init -q "$directory"
        git -C "$directory" remote add origin "$url"
    fi
    if [ "$(git -C "$directory" rev-parse -q --verify HEAD || true)" != "$commit" ]; then
        git -C "$directory" fetch -q --depth 1 origin "$ref"
        git -C "$directory" checkout -q FETCH_HEAD
    fi
    local actual
    actual=$(git -C "$directory" rev-parse HEAD)
    if [ "$actual" != "$commit" ]; then
        echo "pin mismatch for $name: $actual != $commit" >&2
        exit 1
    fi
    printf '  "%s": {"url": "%s", "ref": "%s", "commit": "%s"},\n' "$name" "$url" "$ref" "$commit" >> "$cache_dir/src/pins.tmp"
}

fetch_file() {
    local name=$1 url=$2 digest=$3 path=$cache_dir/fonts/$1
    if [ ! -f "$path" ] || ! echo "$digest  $path" | sha256sum -c --quiet - 2>/dev/null; then
        curl -fsSL -o "$path" "$url"
    fi
    echo "$digest  $path" | sha256sum -c --quiet -
    printf '  "%s": {"url": "%s", "sha256": "%s"},\n' "$name" "$url" "$digest" >> "$cache_dir/src/pins.tmp"
}

noto=https://raw.githubusercontent.com/notofonts/notofonts.github.io/3a2262c1710440df154ef613c8d7a206c51035d8/fonts/NotoSans
rm -f "$cache_dir/src/pins.tmp"
fetch_git stb https://github.com/nothings/stb \
    21866938dc8288aec83f31bb02e655a0d3847cd7 21866938dc8288aec83f31bb02e655a0d3847cd7
fetch_git freetype https://gitlab.freedesktop.org/freetype/freetype.git \
    refs/tags/VER-2-15-0 37515cf56ba3349656049edbed89ffc6f6466f2d
fetch_git kb https://github.com/JimmyLefevre/kb \
    bb4b226e3343f13e3043f3291193f180d54c5c76 bb4b226e3343f13e3043f3291193f180d54c5c76
fetch_git harfbuzz https://github.com/harfbuzz/harfbuzz \
    refs/tags/15.2.0 ed51d202cfd0c29372d3ee056eb0dc715688a410
fetch_git sheenbidi https://github.com/Tehreer/SheenBidi \
    refs/tags/v3.1.0 ad1e91b4fc0f70480bd817931c05699837b1b7fb
fetch_git libunibreak https://github.com/adah1972/libunibreak \
    refs/tags/libunibreak_8_0_1 ff24f284a567a006c183b3507b6c650d6ec68b94
fetch_file NotoSans-Regular-hinted.ttf "$noto/hinted/ttf/NotoSans-Regular.ttf" \
    478c558ea716033cd60c03438f628dfa75694dcf6b5f6d505a2f05fd2b4f3823
fetch_file NotoSans-Regular-unhinted.ttf "$noto/unhinted/ttf/NotoSans-Regular.ttf" \
    f3961a9cde016d41a4879aecda1474d3a36d6bf54fa0e4643de029cc2248b0e8
fetch_file Inter-4.1.zip https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip \
    9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e
{ echo "{"; sed '$ s/,$//' "$cache_dir/src/pins.tmp"; echo "}"; } > "$cache_dir/src/pins.json"

if [ ! -x "$cache_dir/venv/bin/python" ]; then
    uv venv -q --python 3.12 "$cache_dir/venv"
fi
uv pip install -q --python "$cache_dir/venv/bin/python" fonttools==4.69.1 brotli==1.2.1

cd "$cache_dir"
"$cache_dir/venv/bin/python" -I "$spike_dir/spike.py"
