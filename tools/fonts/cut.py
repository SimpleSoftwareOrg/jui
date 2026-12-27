"""Cuts the pinned fonts into per-script chunks (tools/fonts/cut.sh). Arguments: SOURCES FONTS [--check]."""

import hashlib
import io
import pathlib
import sys
import zipfile

import brotli
import pathops
from fontTools import subset
from fontTools.otlLib.optimize.gpos import compact
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont, newTable
from fontTools.ttLib.removeOverlaps import removeOverlaps, skPathFromGlyph, ttfGlyphFromSkPath
from fontTools.ttLib.scaleUpem import scale_upem
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
from fontTools.ttLib.tables._g_l_y_f import Glyph, dropImpliedOnCurvePoints
from fontTools.varLib import instancer

COMMON = ["U+0020-007E", "U+00A0-017F", "U+2010-2027", "U+2030-203A", "U+20AC", "U+2122", "U+2190-2193", "U+2212", "U+FFFD"]
SCRIPTS = {
    "latin": COMMON,
    "cyrillic": ["U+0400-04FF", "U+20B4", "U+20BD", "U+2116"],
    "greek": ["U+0370-03FF"],
}
MARKS = ["U+0300-0304", "U+0306-0308", "U+030A", "U+030C", "U+0327-0328"]
# The core reads none of these. The chunks do without them, so that a theme's fonts fit the web core's font window
# (jui_core_font_window_bytes, tools/fonts/tests/window_test.c).
# Before you add a letter: with Roboto 468 bytes of that window are left, and of budgets.json 208 for Noto Sans SemiBold, 691 for Roboto Medium (#1821).
UNREAD = ["GDEF", "GSUB", "OS/2", "name", "post"]
MARKED = ("noto-sans", "roboto")
EVERY_SCRIPT = ("latin", "cyrillic", "greek")
MONO_SCRIPTS = ("latin", "cyrillic")
FACES = [
    ("noto-sans", "regular", "NotoSans-Regular.ttf", "OFL-NotoSans.txt", EVERY_SCRIPT),
    ("noto-sans", "semibold", "NotoSans-SemiBold.ttf", "OFL-NotoSans.txt", EVERY_SCRIPT),
    ("roboto", "regular", "Roboto-Regular.ttf", "OFL-Roboto.txt", EVERY_SCRIPT),
    ("roboto", "medium", "Roboto-Medium.ttf", "OFL-Roboto.txt", EVERY_SCRIPT),
    ("noto-sans-mono", "regular", "NotoSansMono-Regular.ttf", "OFL-NotoSansMono.txt", MONO_SCRIPTS),
]
LICENCES = {"OFL-NotoSans.txt": "NotoSans-OFL.txt", "OFL-Roboto.txt": "Roboto-OFL.txt", "OFL-NotoSansMono.txt": "NotoSans-OFL.txt"}
ROBOTO_MEMBERS = {"Roboto-Regular.ttf": "unhinted/static/Roboto-Regular.ttf", "Roboto-Medium.ttf": "unhinted/static/Roboto-Medium.ttf"}
EMBED_LIMIT = 131072
ICONS = [
    ("accountCircle", "account_circle"), ("add", "add"), ("arrowBack", "arrow_back"), ("arrowForward", "arrow_forward"),
    ("attachFile", "attach_file"), ("calendarToday", "calendar_today"), ("call", "call"), ("camera", "camera"), ("check", "check"),
    ("close", "close"), ("delete", "delete"), ("download", "download"), ("edit", "edit"), ("event", "event"), ("error", "error"),
    ("fastForward", "fast_forward"), ("favorite", "favorite.fill"), ("favoriteOff", "favorite"), ("folder", "folder"), ("help", "help"),
    ("home", "home"), ("info", "info"), ("locationOn", "place"), ("lock", "lock"), ("lockOpen", "lock_open"), ("mail", "mail"),
    ("menu", "menu"), ("moreVert", "more_vert"), ("moreHoriz", "more_horiz"), ("notificationsOff", "notifications_off"),
    ("notifications", "notifications"), ("pause", "pause"), ("payment", "credit_card"), ("person", "person"), ("phone", "call"),
    ("photo", "photo"), ("play", "play_arrow"), ("print", "print"), ("refresh", "refresh"), ("rewind", "fast_rewind"), ("search", "search"),
    ("send", "send"), ("settings", "settings"), ("share", "share"), ("shoppingCart", "shopping_cart"), ("skipNext", "skip_next"),
    ("skipPrevious", "skip_previous"), ("star", "star.fill"), ("starHalf", "star_half"), ("starOff", "star"), ("stop", "stop"),
    ("upload", "upload"), ("visibility", "visibility"), ("visibilityOff", "visibility_off"), ("volumeDown", "volume_down"),
    ("volumeMute", "volume_mute"), ("volumeOff", "volume_off"), ("volumeUp", "volume_up"), ("warning", "warning"),
    ("expandMore", "expand_more"), ("expandLess", "expand_less"), ("chevronRight", "chevron_right"), ("localBar", "local_bar"),
]
ICON_AXES = {"FILL": 0, "GRAD": 0, "opsz": 24, "wght": 400}
ICON_UNITS = 384
ICON_FIRST = 0xE000
ICON_SOURCE = "google/material-design-icons 10ecc14790612ca8fd164e3f4ffe9c16fc50d5b7, variablefont/MaterialSymbolsOutlined[FILL,GRAD,opsz,wght].ttf"
ICON_NOTICE = f"""The icon font icons-material-*.ttf in this directory is a modified subset of Material Symbols Outlined
by Google, licensed under the Apache License, Version 2.0 (Apache-2.0-MaterialSymbols.txt).
Source: {ICON_SOURCE}.
Changes, made by tools/fonts/cut.py: instanced at {", ".join(f"{axis} {value}" for axis, value in ICON_AXES.items())}
(the filled glyphs are the font's own .fill glyphs); subset to the {len(ICONS)} icons listed in icons.tsv (the A2UI basic
catalogue's, then JUI's own: expand and chevron marks, a glass); rescaled to {ICON_UNITS} units per em; character map replaced by U+{ICON_FIRST:04X} onwards in catalogue order;
hinting, layout, naming and variation tables removed.
"""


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


def moves():
    """The rows of marks.tsv: how far each mark of a face moves (tools/fonts/marks.py)."""
    rows = [line.split("\t") for line in (pathlib.Path(__file__).parent / "marks.tsv").read_text(encoding="utf-8").splitlines()[1:]]
    found = {}
    for family, weight, mark, move in rows:
        found.setdefault((family, weight), {})[int(mark[2:], 16)] = int(move)
    return found


def move_marks(font, moved):
    names, glyphs, widths = font.getBestCmap(), font["glyf"], font["hmtx"]
    for mark, move in moved.items():
        glyph = glyphs[names[mark]]
        for part in glyph.components if glyph.isComposite() else []:
            part.x += move
        if not glyph.isComposite():
            glyph.coordinates.translate((move, 0))
        glyph.recalcBounds(glyphs)
        widths[names[mark]] = (widths[names[mark]][0], glyph.xMin)


def drop_unread(font):
    for tag in UNREAD:
        if tag in font:
            del font[tag]


def join_outlines(font):
    """Outlines that lie over each other become one: the distance field would draw a hidden edge as a crack (#1821). A letter whose parts
    overlap gets an outline of its own. A part that no letter uses any more keeps its number, for the kerning, and loses its outline."""
    removeOverlaps(font)
    glyphs, order, shapes = font["glyf"], font.getGlyphOrder(), font.getGlyphSet()
    for name in order:
        if glyphs[name].isComposite():
            apart = skPathFromGlyph(name, shapes)
            joined = pathops.simplify(apart, clockwise=apart.clockwise)
            if len(list(joined.contours)) != len(list(apart.contours)):
                glyphs[name] = ttfGlyphFromSkPath(joined)
    used, waiting = set(), [order[0], *font.getBestCmap().values()]
    while waiting:
        name = waiting.pop()
        waiting.extend(glyphs[name].getComponentNames(glyphs) if name not in used else [])
        used.add(name)
    for name in order:
        if name not in used:
            glyphs[name] = Glyph()


def shorten(font):
    """The same shapes in fewer bytes: without the points in the middle of their neighbours, which a reader puts back, and with one outline for
    letters that look the same."""
    glyphs, first = font["glyf"], {}
    for name in font.getGlyphOrder():
        glyph = glyphs[name]
        if glyph.numberOfContours > 0:
            dropImpliedOnCurvePoints(glyph)
            glyph.recalcBounds(glyphs)
            same = first.setdefault(glyph.compile(glyphs), name)
            if same != name:
                pen = TTGlyphPen(font.getGlyphSet())
                pen.addComponent(same, (1, 0, 0, 1, 0, 0))
                glyphs[name] = pen.glyph()
                glyphs[name].recalcBounds(glyphs)


def cut(source, ranges, moved=None):
    font = TTFont(io.BytesIO(source), recalcTimestamp=False)
    subsetter = subset.Subsetter(options())
    subsetter.populate(unicodes=codepoints(ranges))
    subsetter.subset(font)
    if moved:
        move_marks(font, moved)
    join_outlines(font)
    shorten(font)
    compact(font, 1)
    drop_unread(font)
    output = io.BytesIO()
    font.save(output)
    return output.getvalue()


def icon_font(directory):
    font = instancer.instantiateVariableFont(TTFont(directory / "MaterialSymbolsOutlined.ttf", recalcTimestamp=False), ICON_AXES)
    chosen = subset.Options()
    chosen.layout_features = []
    chosen.hinting = False
    chosen.notdef_outline = False
    chosen.recalc_timestamp = False
    subsetter = subset.Subsetter(chosen)
    subsetter.populate(glyphs=sorted({glyph for _, glyph in ICONS}))
    subsetter.subset(font)
    table = newTable("cmap")
    table.tableVersion = 0
    record = CmapSubtable.newSubtable(4)
    record.platformID, record.platEncID, record.language = 3, 1, 0
    record.cmap = {ICON_FIRST + index: glyph for index, (_, glyph) in enumerate(ICONS)}
    table.tables = [record]
    font["cmap"] = table
    join_outlines(font)
    scale_upem(font, ICON_UNITS)
    shorten(font)
    for tag in ("OS/2", "post", "name", "gasp", "prep", "STAT", "GSUB", "GPOS", "HVAR", "MVAR", "fvar", "avar", "gvar", "DSIG", "meta"):
        if tag in font:
            del font[tag]
    output = io.BytesIO()
    font.save(output)
    return output.getvalue()


def icons(directory):
    data = icon_font(directory)
    digest = hashlib.sha256(data).hexdigest()
    name = f"icons-material-{digest[:12]}.ttf"
    header = ["index", "name", "glyph", "codepoint"]
    lines = [header] + [[str(index), icon, glyph, f"{ICON_FIRST + index:04X}"] for index, (icon, glyph) in enumerate(ICONS)]
    files = {name: data, "icons.tsv": "".join("\t".join(line) + "\n" for line in lines).encode(),
             "NOTICE-MaterialSymbols.txt": ICON_NOTICE.encode(),
             "Apache-2.0-MaterialSymbols.txt": (directory / "MaterialSymbols-LICENSE.txt").read_bytes()}
    row = [name, "material-symbols", "outlined", "icons", "", str(len(TTFont(io.BytesIO(data)).getGlyphOrder())), str(len(data)),
           str(len(brotli.compress(data, quality=11))), digest, "Apache-2.0-MaterialSymbols.txt"]
    return files, row


def sources(directory):
    with zipfile.ZipFile(directory / "Roboto_v3.016.zip") as archive:
        found = {name: archive.read(member) for name, member in ROBOTO_MEMBERS.items()}
    for _, _, name, _, _ in FACES:
        if name not in found:
            found[name] = (directory / name).read_bytes()
    return found


def chunks(directory):
    found = sources(directory)
    files, rows = {}, []
    for family, weight, name, licence, scripts in FACES:
        for script, ranges in SCRIPTS.items():
            if script not in scripts:
                continue
            marked = script == "latin" and family in MARKED
            ranges = ranges + MARKS if marked else ranges
            data = cut(found[name], ranges, moves()[family, weight] if marked else None)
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
    lines += ["c_embed(", '    name = "advances",', '    src = "advances.tsv",', '    symbol = "advances",',
              f"    max_bytes = {EMBED_LIMIT},", '    visibility = ["PUBLIC"],', ")", ""]
    return "\n".join(lines).rstrip("\n") + "\n"


def table(rows):
    header = ["chunk", "family", "weight", "script", "codepoints", "glyphs", "bytes", "brotli_bytes", "sha256", "licence"]
    return "".join("\t".join(row) + "\n" for row in [header] + rows)


def runs(numbers):
    found = []
    for number in sorted(numbers):
        if found and number == found[-1][-1] + 1:
            found[-1].append(number)
        else:
            found.append([number])
    return found


def widest_kerning(font):
    """For each glyph the most that kerning adds to its advance when it is the left one of a pair: of each pair lookup the largest of its
    subtables, the lookups summed. Only glyphs with more than 0."""
    most = {}
    for lookup in font["GPOS"].table.LookupList.Lookup if "GPOS" in font else []:
        tables = [getattr(table, "ExtSubTable", table) for table in lookup.SubTable]
        if not tables or lookup.LookupType not in (2, 9) or tables[0].__class__.__name__ != "PairPos":
            continue
        of_lookup = {}
        for table in tables:
            for index, left in enumerate(table.Coverage.glyphs):
                if table.Format == 1:
                    values = [pair.Value1 for pair in table.PairSet[index].PairValueRecord]
                else:
                    values = [record.Value1 for record in table.Class1Record[table.ClassDef1.classDefs.get(left, 0)].Class2Record]
                of_lookup[left] = max([of_lookup.get(left, 0)] + [getattr(value, "XAdvance", 0) for value in values])
        for left, value in of_lookup.items():
            most[left] = most.get(left, 0) + value
    return most


def advances(files, rows):
    """The signs of each face and their widths: a line for each range without a gap. Its last column: the signs of the range that
    kerning can make wider, each with the most it adds."""
    faces, kerned = {}, {}
    for chunk, family, weight, *_ in rows:
        font = TTFont(io.BytesIO(files[chunk]))
        widths = {sign: font["hmtx"][glyph][0] for sign, glyph in font.getBestCmap().items()}
        face = (family, weight, font["head"].unitsPerEm)
        faces.setdefault(face, {}).update(widths)
        kerning = widest_kerning(font)
        kerned.setdefault(face, {}).update({sign: kerning[glyph] for sign, glyph in font.getBestCmap().items() if kerning.get(glyph)})
    lines = ["\t".join(["family", "weight", "units_per_em", "first", "last", "advances", "max_kerning"])]
    for (family, weight, units), widths in faces.items():
        more = kerned[(family, weight, units)]
        lines += ["\t".join([family, weight, str(units), f"U+{run[0]:04X}", f"U+{run[-1]:04X}", ",".join(str(widths[sign]) for sign in run),
                             ",".join(f"U+{sign:04X}={more[sign]}" for sign in run if sign in more)])
                  for run in runs(widths)]
    return "\n".join(lines) + "\n"


def main():
    directory, fonts = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    files, rows = chunks(directory)
    icon_files, icon_row = icons(directory)
    files.update(icon_files)
    files["faces.tsv"] = table(rows).encode()
    files["advances.tsv"] = advances(files, rows).encode()
    files["BUCK"] = buck(rows + [icon_row]).encode()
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
    for row in rows + [icon_row]:
        print(f"{row[0]}: {row[5]} glyphs, {row[6]} B, {row[7]} B brotli")
    return 0


if __name__ == "__main__":
    sys.exit(main())
