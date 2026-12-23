"""Writes tools/fonts/marks.tsv: how far each combining mark must move, in font units, to stand where the font's own composed letters have it.
A font without mark positioning draws a mark at the end of the letter before it. For each mark this takes the small letters that the font
builds from a letter and that mark (e and U+0301 in U+00E9), and writes the median distance. tools/fonts/cut.py moves the marks by it.
Arguments: SOURCES ROOT [--check]."""

import importlib.util
import io
import pathlib
import statistics
import sys
import unicodedata

from fontTools.ttLib import TTFont

DOTTED = set("ijіїј")


def cutter(root):
    spec = importlib.util.spec_from_file_location("cut", root / "tools" / "fonts" / "cut.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def middle(glyphs, name):
    columns = [column for column, _ in glyphs[name].getCoordinates(glyphs)[0]]
    return (min(columns) + max(columns)) / 2


def distances(font, mark):
    names, glyphs, widths, found = font.getBestCmap(), font["glyf"], font["hmtx"], []
    for point in sorted(names):
        parts = unicodedata.normalize("NFD", chr(point))
        letter = parts[0]
        if len(parts) != 2 or ord(parts[1]) != mark or letter in DOTTED or not letter.islower() or not glyphs[names[point]].isComposite():
            continue
        base = names[ord(letter)]
        found += [middle(glyphs, part.glyphName) + part.x - widths[base][0] - middle(glyphs, names[mark])
                  for part in glyphs[names[point]].components if part.glyphName != base]
    return found


def main():
    root = pathlib.Path(sys.argv[2])
    cut = cutter(root)
    found = cut.sources(pathlib.Path(sys.argv[1]))
    lines = ["\t".join(["family", "weight", "mark", "move"])]
    for family, weight, name, _, _ in cut.FACES:
        if family in cut.MARKED:
            font = TTFont(io.BytesIO(found[name]))
            lines += [f"{family}\t{weight}\tU+{mark:04X}\t{round(statistics.median(distances(font, mark)))}" for mark in cut.codepoints(cut.MARKS)]
    target, text = root / "tools" / "fonts" / "marks.tsv", "\n".join(lines) + "\n"
    if "--check" in sys.argv[3:]:
        same = target.is_file() and target.read_text(encoding="utf-8") == text
        print("marks: up to date" if same else "marks: tools/fonts/marks.tsv differs from tools/fonts/marks.py")
        return 0 if same else 1
    target.write_text(text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
