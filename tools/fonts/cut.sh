#!/usr/bin/env bash
# tools/fonts/cut.sh: cuts the pinned upstream fonts into the per-script chunks in tools/fonts/chunks/ (J17, #105) and writes its
# faces.tsv, BUCK and advances.tsv (the signs of each face and their widths, docs/theme.md). Faces: Noto Sans (Ant) Regular and SemiBold,
# Roboto (Material) Regular and Medium; scripts: latin, cyrillic, greek; and Noto Sans Mono Regular, the code style's face in both themes
# (#604), in latin and cyrillic only.
# It also cuts the icon font (#20): the A2UI basic catalogue's icons from Material Symbols Outlined (Apache-2.0), listed in
# chunks/icons.tsv with their notice, and tools/fonts/icons.py writes icons/src/names.c from that list.
# The Latin chunks of Noto Sans and Roboto also hold the common combining marks, moved over the letter before them by the distances in
# marks.tsv, which tools/fonts/marks.py measures on the same fonts (#1215).
# Outlines that lie over each other are joined, or the distance field would draw their hidden edges as cracks (#1821, tools/fonts/tests/edges_test.c).
# Each chunk is a plain TTF with GPOS kerning, no hinting, named by its content hash. Downloads go to JUI_FONTS_CACHE/src and are
# checked by SHA-256, kept ones too (fetch.sh); fontTools is one of them. Then tools/fonts/breaks.py writes text/breaks/src/table.c from the Unicode 16.0.0 line break and
# grapheme properties of the codepoints the chunks ship. Run from anywhere; exit 0 when both are up to date (with --check: when they already were).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cache="${JUI_FONTS_CACHE:?set JUI_FONTS_CACHE to a cache directory outside the repository}"
mkdir -p "$cache/src" "$cache/tmp"
export TMPDIR="$cache/tmp"

noto=https://raw.githubusercontent.com/notofonts/notofonts.github.io/3a2262c1710440df154ef613c8d7a206c51035d8
roboto=https://github.com/googlefonts/roboto-3-classic
noto_licence=https://raw.githubusercontent.com/notofonts/latin-greek-cyrillic/NotoSans-v2.015/OFL.txt
ucd=https://www.unicode.org/Public/16.0.0/ucd
symbols=https://raw.githubusercontent.com/google/material-design-icons/10ecc14790612ca8fd164e3f4ffe9c16fc50d5b7
wheels=https://files.pythonhosted.org/packages
abi=manylinux2014_x86_64.manylinux_2_17_x86_64
# fontTools' removeOverlaps needs skia-pathops (BSD-3-Clause). Only the cut uses these three, nothing of them is shipped.
fonttools=fonttools-4.69.1-cp312-cp312-$abi.whl
brotli=brotli-1.2.1-cp312-cp312-$abi.whl
pathops=skia_pathops-0.9.2-cp310-abi3-$abi.whl
"$here/fetch.sh" "$cache/src" <<PINS
NotoSans-Regular.ttf $noto/fonts/NotoSans/unhinted/ttf/NotoSans-Regular.ttf f3961a9cde016d41a4879aecda1474d3a36d6bf54fa0e4643de029cc2248b0e8
NotoSans-SemiBold.ttf $noto/fonts/NotoSans/unhinted/ttf/NotoSans-SemiBold.ttf a7af8d4a11e8e49fea9a19786a6469210b512cd4061413e8036bdd2425722795
NotoSansMono-Regular.ttf $noto/fonts/NotoSansMono/unhinted/ttf/NotoSansMono-Regular.ttf b08581eed23b186c88738cebd46f40773650fbf8abc985d439a1642b6886af20
NotoSans-OFL.txt $noto_licence cee9892f9f0cc8fe882c9e9537ee6a89621d86ee7ceaf70b02e2b2b1c25c061a
Roboto_v3.016.zip $roboto/releases/download/v3.016/Roboto_v3.016.zip 1653dbe12f248da8fb0b9920db7b9496cd677ed3981154f6f15285c8bd4e334f
LineBreak.txt $ucd/LineBreak.txt e97e4259d0d20fab150b9c7b4b28abfae5cd78ca97e7f4ac6ed20d685d5f4a7c
GraphemeBreakProperty.txt $ucd/auxiliary/GraphemeBreakProperty.txt c29360bd6f7132811d701d29069541e827eb44bfc4c8fbde8c370d6982689dc1
Roboto-OFL.txt https://raw.githubusercontent.com/googlefonts/roboto-3-classic/v3.016/OFL.txt 061402327a96aadb0bfb694a960ed289ecd38d383e396243831ab81feb109c41
MaterialSymbolsOutlined.ttf $symbols/variablefont/MaterialSymbolsOutlined%5BFILL,GRAD,opsz,wght%5D.ttf f7837ba8573d9a7a74931618ced8307bc81f96d49af296bf6c8052c772ed5282
MaterialSymbols-LICENSE.txt $symbols/LICENSE 58d1e17ffe5109a7ae296caafcadfdbe6a7d176f0bc4ab01e12a689b0499d8bd
$pathops $wheels/b4/20/711d733b252696aedd78175e0f60acd42299de680d5a50a2750b96578841/$pathops d94c18a60b1e56910240a65dcc841cca37067f6432a4881d20baff17b6d77915
$fonttools $wheels/ba/5e/f81d7eb69048a5216b28b32f24c85f4ec6d3502cef7e2ebcb968b6a8e1fb/$fonttools b5d90b9fac1989a85661c3e4b2a9d482f98b62b7fdc817178f117a26e7329118
$brotli $wheels/b6/cc/b0b5b6b1ff4544bec3a702d5ad2e0badf22db296d16277a6ee59dabaffdc/$brotli 4b9dd0173ca5e01d1eb307d3c184fe8c09bdc168ede560889b1018d216d38c61
PINS

# The wheels are unpacked, not installed: no index is asked, so nothing comes from outside but what is pinned above.
rm -rf "$cache/venv"
base="$(command -v python3.12 || uv python find 3.12)" || { echo "cut: Python 3.12 is needed, for which the wheels are built" >&2; exit 1; }
"$base" -m venv --without-pip "$cache/venv"
for wheel in "$fonttools" "$brotli" "$pathops"; do
  "$cache/venv/bin/python" -I -m zipfile -e "$cache/src/$wheel" "$cache/venv/lib/python3.12/site-packages"
done
"$cache/venv/bin/python" -I "$here/marks.py" "$cache/src" "$root" "$@"
"$cache/venv/bin/python" -I "$here/cut.py" "$cache/src" "$here/chunks" "$@"
"$cache/venv/bin/python" -I "$here/breaks.py" "$cache/src" "$root" "$@"
"$cache/venv/bin/python" -I "$here/icons.py" "$root" "$@"
