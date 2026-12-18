"""Cuts the pinned fonts into per-script chunks (tools/fonts/cut.sh). Arguments: SOURCES FONTS [--check]."""

import hashlib
import io
import pathlib
import sys
import zipfile

import brotli
from fontTools import subset
from fontTools.ttLib import TTFont

COMMON = ["U+0020-007E", "U+00A0-017F", "U+2010-2027", "U+2030-203A", "U+20AC", "U+2122", "U+2190-2193", "U+2212", "U+FFFD"]
SCRIPTS = {
    "latin": COMMON,
    "cyrillic": ["U+0400-04FF", "U+20B4", "U+20BD", "U+2116"],
    "greek": ["U+0370-03FF"],
}
FACES = [
    ("noto-sans", "regular", "NotoSans-Regular.ttf", "OFL-NotoSans.txt"),
    ("noto-sans", "semibold", "NotoSans-SemiBold.ttf", "OFL-NotoSans.txt"),
    ("roboto", "regular", "Roboto-Regular.ttf", "OFL-Roboto.txt"),
    ("roboto", "medium", "Roboto-Medium.ttf", "OFL-Roboto.txt"),
]
LICENCES = {"OFL-NotoSans.txt": "NotoSans-OFL.txt", "OFL-Roboto.txt": "Roboto-OFL.txt"}
ROBOTO_MEMBERS = {"Roboto-Regular.ttf": "unhinted/static/Roboto-Regular.ttf", "Roboto-Medium.ttf": "unhinted/static/Roboto-Medium.ttf"}
EMBED_LIMIT = 131072


def codepoints(ranges):
    points = []
    for item in ranges:
        first, _, last = item[2:].partition("-")
        points.extend(range(int(first, 16), int(last or first, 16) + 1))
    return points


def options():
    chosen = subset.Options()
    chosen.layout_features = ["kern"]
    chosen.hinting = False
    chosen.desubroutinize = True
    chosen.name_IDs = [1, 2]
    chosen.notdef_outline = True
    chosen.recalc_bounds = True
    chosen.recalc_timestamp = False
    chosen.drop_tables += ["DSIG", "STAT", "MVAR", "HVAR", "gasp", "prep", "fpgm", "cvt "]
    return chosen


def cut(source, ranges):
    font = TTFont(io.BytesIO(source), recalcTimestamp=False)
    subsetter = subset.Subsetter(options())
    subsetter.populate(unicodes=codepoints(ranges))
    subsetter.subset(font)
    output = io.BytesIO()
    font.save(output)
    return output.getvalue()


def sources(directory):
    with zipfile.ZipFile(directory / "Roboto_v3.016.zip") as archive:
        found = {name: archive.read(member) for name, member in ROBOTO_MEMBERS.items()}
    for _, _, name, _ in FACES:
        if name not in found:
            found[name] = (directory / name).read_bytes()
    return found


def chunks(directory):
    found = sources(directory)
    files, rows = {}, []
    for family, weight, name, licence in FACES:
        for script, ranges in SCRIPTS.items():
            data = cut(found[name], ranges)
            digest = hashlib.sha256(data).hexdigest()
            chunk = f"{family}-{weight}-{script}-{digest[:12]}.ttf"
            files[chunk] = data
            glyphs = len(TTFont(io.BytesIO(data)).getGlyphOrder())
            rows.append([chunk, family, weight, script, ",".join(ranges), str(glyphs), str(len(data)),
                         str(len(brotli.compress(data, quality=11))), digest, licence])
    for target, origin in LICENCES.items():
        files[target] = (directory / origin).read_bytes()
    return files, rows


def symbol(chunk):
    return chunk.rsplit("-", 1)[0].replace("noto-sans", "noto").replace("-", "_")


def buck(rows):
    lines = ['load("@gate//rules:c.bzl", "c_embed")', ""]
    for row in rows:
        lines += ["c_embed(", f'    name = "{symbol(row[0])}",', f'    src = "{row[0]}",', f'    symbol = "{symbol(row[0])}",',
                  f"    max_bytes = {EMBED_LIMIT},", '    visibility = ["PUBLIC"],', ")", ""]
    return "\n".join(lines).rstrip("\n") + "\n"


def table(rows):
    header = ["chunk", "family", "weight", "script", "codepoints", "glyphs", "bytes", "brotli_bytes", "sha256", "licence"]
    return "".join("\t".join(row) + "\n" for row in [header] + rows)


def main():
    directory, fonts = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    files, rows = chunks(directory)
    files["faces.tsv"] = table(rows).encode()
    files["BUCK"] = buck(rows).encode()
    present = {path.name: path.read_bytes() for path in fonts.iterdir() if path.is_file()} if fonts.is_dir() else {}
    if "--check" in sys.argv[3:]:
        stale = sorted(set(present) ^ set(files) | {name for name in files if present.get(name) != files[name]})
        print("fonts: up to date" if not stale else "fonts: differs from tools/fonts/cut.sh: " + " ".join(stale))
        return 1 if stale else 0
    fonts.mkdir(exist_ok=True)
    for name in set(present) - set(files):
        (fonts / name).unlink()
    for name, data in files.items():
        (fonts / name).write_bytes(data)
    for row in rows:
        print(f"{row[0]}: {row[5]} glyphs, {row[6]} B, {row[7]} B brotli")
    return 0


if __name__ == "__main__":
    sys.exit(main())
