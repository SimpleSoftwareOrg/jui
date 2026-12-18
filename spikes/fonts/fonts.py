"""Helpers for run.sh: font chunks and their sizes, a glyph-pack size estimate, font table probes, browser cells,
an optional CDN probe, and the report tables."""

import base64
import gzip
import io
import json
import lzma
import pathlib
import re
import struct
import subprocess
import sys
import tarfile
import urllib.request

import brotli
from fontTools.ttLib import TTFont
from PIL import Image

COMMON = ["U+0020-007E", "U+00A0-017F", "U+2010-2027", "U+2030-203A", "U+20AC", "U+2122", "U+2190-2193", "U+2212",
          "U+FFFD"]
CHUNKS = {
    "latin": COMMON,
    "cyrillic": ["U+0400-04FF", "U+20B4", "U+20BD", "U+2116"],
    "greek": ["U+0370-03FF"],
    "bulgarian": ["U+0400", "U+040D", "U+0410-044F", "U+0450", "U+045D", "U+2116"],
    "latin+cyrillic": COMMON + ["U+0400-04FF", "U+20B4", "U+20BD", "U+2116"],
    "all": COMMON + ["U+0370-03FF", "U+0400-04FF", "U+20B4", "U+20BD", "U+2116"],
}
KERN_ONLY = ["--layout-features=kern", "--no-hinting", "--desubroutinize", "--name-IDs=1,2"]
SAMPLE = "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω"
CHROME_AGENT = ("Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 "
                "Safari/537.36")


def compressed(payload):
    return {"raw": len(payload), "gzip": len(gzip.compress(payload, 9, mtime=0)),
            "brotli": len(brotli.compress(payload, quality=11))}


def run_subset(source, unicodes, output, flavor=None):
    command = [sys.executable, "-I", "-m", "fontTools.subset", str(source), f"--unicodes={','.join(unicodes)}",
               f"--output-file={output}", "--notdef-outline", "--recalc-bounds"] + KERN_ONLY
    if flavor:
        command.append(f"--flavor={flavor}")
    subprocess.run(command, check=True)


def glyph_pack(path):
    font = TTFont(path)
    glyf, hmtx, cmap = font["glyf"], font["hmtx"], font.getBestCmap()
    order = font.getGlyphOrder()
    index = {name: number for number, name in enumerate(order)}
    hhea = font["hhea"]
    out = bytearray(struct.pack("<HHhhh", len(order), font["head"].unitsPerEm, hhea.ascent, hhea.descent,
                                hhea.lineGap))
    for codepoint, name in sorted(cmap.items()):
        out += struct.pack("<IH", codepoint, index[name])
    for name in order:
        glyph = glyf[name]
        advance, bearing = hmtx[name]
        coordinates, ends, flags = glyph.getCoordinates(glyf) if glyph.numberOfContours else ([], [], [])
        bounds = (glyph.xMin, glyph.yMin, glyph.xMax, glyph.yMax) if glyph.numberOfContours else (0, 0, 0, 0)
        out += struct.pack("<Hhhhhh HH", advance, bearing, *bounds, len(ends), len(coordinates))
        out += b"".join(struct.pack("<H", end) for end in ends)
        out += bytes(flag & 1 for flag in flags)
        previous = (0, 0)
        for point in coordinates:
            out += struct.pack("<hh", point[0] - previous[0], point[1] - previous[1])
            previous = point
    kerning = b"".join(font.reader[tag] for tag in ("GDEF", "GPOS") if tag in font.reader)
    return {"outlines_metrics_cmap": compressed(bytes(out)), "with_gpos": compressed(bytes(out) + kerning)}


def chunks(cache):
    cache = pathlib.Path(cache)
    fonts, out = cache / "fonts", cache / "out" / "chunks"
    out.mkdir(parents=True, exist_ok=True)
    source = fonts / "NotoSans-Regular-unhinted.ttf"
    results = {}
    for name, unicodes in CHUNKS.items():
        stem = name.replace("+", "-")
        ttf, woff2 = out / f"{stem}.ttf", out / f"{stem}.woff2"
        run_subset(source, unicodes, ttf)
        run_subset(source, unicodes, woff2, "woff2")
        font = TTFont(ttf)
        results[name] = {"glyphs": len(font.getGlyphOrder()), "codepoints": len(font.getBestCmap()),
                         "ttf": compressed(ttf.read_bytes()), "woff2": woff2.stat().st_size,
                         "pack": glyph_pack(ttf)}
    (out / "chunks.json").write_text(json.dumps(results, indent=1))
    subprocess.run(["cp", str(out / "all.ttf"), str(fonts / "noto-subset.ttf")], check=True)


def deb_member(deb, member, target):
    data = pathlib.Path(deb).read_bytes()
    offset = 8
    while offset < len(data):
        name = data[offset:offset + 16].decode().strip().rstrip("/")
        size = int(data[offset + 48:offset + 58].decode().strip())
        body = data[offset + 60:offset + 60 + size]
        if name.startswith("data.tar"):
            raw = lzma.decompress(body) if name.endswith(".xz") else body
            with tarfile.open(fileobj=io.BytesIO(raw)) as archive:
                pathlib.Path(target).write_bytes(archive.extractfile(member).read())
                return
        offset += 60 + size + (size & 1)
    sys.exit(f"{member} not found in {deb}")


def table_probe(path):
    font = TTFont(path, fontNumber=0, lazy=True)
    tags = sorted(font.reader.keys())
    outline = "CFF2" if "CFF2" in tags else "CFF" if "CFF " in tags else "glyf" if "glyf" in tags else "none"
    axes = [f"{axis.axisTag} {axis.minValue:g}-{axis.maxValue:g} default {axis.defaultValue:g}"
            for axis in font["fvar"].axes] if "fvar" in tags else []
    colour = [tag.strip() for tag in tags if tag in ("COLR", "CBDT", "sbix", "SVG ")]
    name = font["name"]
    collection = pathlib.Path(path).read_bytes()[:4] == b"ttcf"
    return {"family": str(name.getDebugName(1)), "version": str(name.getDebugName(5)), "outline": outline,
            "axes": axes, "colour": colour, "collection": collection, "glyphs": font["maxp"].numGlyphs,
            "kern": "kern" in tags, "gpos": "GPOS" in tags}


def probe_tables(listing, output):
    rows = []
    for line in pathlib.Path(listing).read_text().splitlines():
        label, path = line.split("\t")
        row = {"label": label, "file": pathlib.Path(path).name, "bytes": pathlib.Path(path).stat().st_size}
        row.update(table_probe(path))
        rows.append(row)
    pathlib.Path(output).write_text(json.dumps(rows, indent=1))


def cells(web_json, family, directory):
    result = json.loads(pathlib.Path(web_json).read_text())
    directory = pathlib.Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    for cell_set in result["cells"][family]:
        header = [f"{cell_set['width']} {cell_set['height']} {cell_set['originX']} {cell_set['originY']} "
                  f"{len(cell_set['glyphs'])}"]
        payload = bytearray()
        for glyph in cell_set["glyphs"]:
            header.append(str(glyph["codepoint"]))
            payload += base64.b64decode(glyph["data"])
        (directory / f"cells-{cell_set['size']}.txt").write_text("\n".join(header) + "\n")
        (directory / f"cells-{cell_set['size']}.bin").write_bytes(bytes(payload))


def fetch(url):
    request = urllib.request.Request(url, headers={"User-Agent": CHROME_AGENT})
    with urllib.request.urlopen(request, timeout=30) as response:
        headers = {key.lower(): value for key, value in response.headers.items()}
        return response.read(), headers


def css_faces(css):
    faces = []
    for comment, block in re.findall(r"(?:/\*\s*([\w-]+)\s*\*/\s*)?@font-face\s*{([^}]*)}", css):
        url = re.search(r"url\(([^)]+)\)", block)
        ranges = re.search(r"unicode-range:\s*([^;]+);", block)
        if url:
            faces.append({"subset": comment or "", "url": url.group(1).strip("'\""),
                          "unicode_range": ranges.group(1) if ranges else ""})
    return faces


def cdn_probe(output):
    sources = {
        "google": "https://fonts.googleapis.com/css2?family=Noto+Sans:wght@400&display=swap",
        "bunny": "https://fonts.bunny.net/css?family=noto-sans:400",
    }
    results = {}
    for name, url in sources.items():
        css, css_headers = fetch(url)
        faces = [face for face in css_faces(css.decode()) if face["subset"] in ("latin", "cyrillic", "greek")
                 or (name == "bunny" and face["url"].endswith(".woff2")
                     and any(key in face["url"] for key in ("-latin-400", "-cyrillic-400", "-greek-400")))]
        rows = []
        for face in faces:
            body, headers = fetch(face["url"])
            rows.append({"subset": face["subset"] or face["url"].rsplit("/", 1)[-1], "bytes": len(body),
                         "format": body[:4].decode("latin-1"), "acao": headers.get("access-control-allow-origin"),
                         "cache_control": headers.get("cache-control")})
        results[name] = {"css_cache_control": css_headers.get("cache-control"),
                         "css_acao": css_headers.get("access-control-allow-origin"), "files": rows}
    jsdelivr = []
    for subset in ("latin", "cyrillic", "greek"):
        url = f"https://cdn.jsdelivr.net/fontsource/fonts/noto-sans@latest/{subset}-400-normal.woff2"
        body, headers = fetch(url)
        jsdelivr.append({"subset": subset, "bytes": len(body), "format": body[:4].decode("latin-1"),
                         "acao": headers.get("access-control-allow-origin"),
                         "cache_control": headers.get("cache-control")})
    results["jsdelivr-fontsource"] = {"files": jsdelivr}
    pathlib.Path(output).write_text(json.dumps(results, indent=1))


def sizes(*paths):
    print(json.dumps({pathlib.Path(path).name: compressed(pathlib.Path(path).read_bytes()) for path in paths}))


def pgm_to_png(source, target):
    Image.open(source).save(target, format="PNG", optimize=True)


def kib(value):
    return f"{value / 1024:.1f}"


def read_jsonl(path):
    path = pathlib.Path(path)
    return [json.loads(line) for line in path.read_text().splitlines() if line.strip()] if path.exists() else []


def chunk_table(chunks_json):
    lines = ["| chunk | glyphs | codepoints | TTF raw | TTF gz | TTF br | woff2 | pack br | pack + GPOS br |",
             "|" + "---|" * 9]
    for name, row in chunks_json.items():
        lines.append(f"| {name} | {row['glyphs']} | {row['codepoints']} | {kib(row['ttf']['raw'])} | "
                     f"{kib(row['ttf']['gzip'])} | {kib(row['ttf']['brotli'])} | {kib(row['woff2'])} | "
                     f"{kib(row['pack']['outlines_metrics_cmap']['brotli'])} | {kib(row['pack']['with_gpos']['brotli'])} |")
    return lines


def quality_table(rows, title):
    lines = [f"\n{title}\n", "| scale | css px | method | mean diff vs stb | max | ink ratio | solid share |",
             "|" + "---|" * 7]
    for row in rows:
        if row["kind"] == "quality":
            lines.append(f"| {row['scale']}× | {row['css_px']} | {row['method']} | "
                         f"{row['mean_difference_vs_stb']:.1f} | {row['maximum_difference_vs_stb']} | "
                         f"{row['ink_ratio_vs_stb']:.3f} | {row['solid_share']:.3f} |")
    return lines


def timing_tables(web):
    timing = web["timing"]
    lines = ["\n| fillText + getImageData per glyph cell | px | first run ms (80 glyphs) | median ms | µs per glyph |",
             "|---|---|---|---|---|"]
    for row in timing["cells"]:
        lines.append(f"| {row['family']} | {row['size']} | {row['firstMs']:.2f} | {row['medianMs']:.2f} | "
                     f"{row['microsecondsPerGlyph']:.1f} |")
    lines += ["\n| one sheet of 80 glyphs, one getImageData | px | first ms | median ms |", "|---|---|---|---|"]
    for row in timing["sheets"]:
        lines.append(f"| {row['family']} | {row['size']} | {row['firstMs']:.2f} | {row['medianMs']:.2f} |")
    lines += ["\n| SDF in wasm (raster → field) | raster px | factor | tile | median ms (80) | µs per glyph |",
              "|---|---|---|---|---|---|"]
    for row in timing["fields"]:
        lines.append(f"| {row['family']} | {row['rasterSize']} | {row['factor']} | {row['tile'][0]}×{row['tile'][1]} | "
                     f"{row['medianMs']:.2f} | {row['microsecondsPerGlyph']:.1f} |")
    stb = timing["stb"]
    lines += [f"\nstb in wasm: InitFont {stb['openMs']:.3f} ms (ok={stb['opened']}), arena peak "
              f"{stb['arenaPeakBytes']} B", "| px | first ms (80) | median ms | µs per glyph |", "|---|---|---|---|"]
    for row in stb["rows"]:
        lines.append(f"| {row['size']} | {row['firstMs']:.2f} | {row['medianMs']:.2f} | "
                     f"{row['microsecondsPerGlyph']:.1f} |")
    for row in timing["measureText"]:
        lines.append(f"\nmeasureText {row['family']}: {row['microsecondsPerCall']:.2f} µs per call")
    lines.append(f"\nSDF scratch (static): {timing['scratchBytes']} B")
    return lines


def report(cache, images):
    cache, images = pathlib.Path(cache), pathlib.Path(images)
    out = cache / "out"
    images.mkdir(parents=True, exist_ok=True)
    web = json.loads((out / "web.json").read_text())
    for cell_set in web["cells"].values():
        for size in cell_set:
            for glyph in size["glyphs"]:
                glyph.pop("data")
    chunks_json = json.loads((out / "chunks" / "chunks.json").read_text())
    results = {"web": web, "chunks": chunks_json, "tables": json.loads((out / "tables.json").read_text()),
               "stb_probe": read_jsonl(out / "probe.jsonl"), "fontconfig": (out / "fontconfig.txt").read_text(),
               "quality_noto": read_jsonl(out / "quality-noto.jsonl"),
               "quality_noto_precise": read_jsonl(out / "quality-noto-precise.jsonl"),
               "quality_system": read_jsonl(out / "quality-system.jsonl")}
    for name in ("cdn.json", "msdf-time.json", "sizes.json", "fontconfig-time.json"):
        if (out / name).exists():
            results[name.split(".")[0]] = json.loads((out / name).read_text())
    for name in ("quality-1x", "quality-1x-zoom", "quality-2x", "quality-2x-zoom"):
        pgm_to_png(out / "noto-precise" / f"{name}.pgm", images / f"{name}.png")
    (out / "results.json").write_text(json.dumps(results, indent=1))
    lines = chunk_table(chunks_json)
    lines += quality_table(results["quality_noto"], "Noto subset: browser fillText (FontFace) vs stb vs fields")
    lines += quality_table(results["quality_noto_precise"], "Noto subset, textRendering = geometricPrecision")
    lines += quality_table(results["quality_system"], "system-ui: browser fillText vs stb on the fc-match sans-serif file")
    lines += [f"\n{json.dumps(row)}" for row in results["quality_noto"] if row["kind"] != "quality"]
    lines += timing_tables(web)
    lines += ["\n| label | file | bytes | family | version | outline | axes | colour | glyphs |", "|" + "---|" * 9]
    for row in results["tables"]:
        lines.append(f"| {row['label']} | {row['file']} | {row['bytes']} | {row['family']} | {row['version']} | "
                     f"{row['outline']} | {'; '.join(row['axes'])} | {','.join(row['colour'])} | {row['glyphs']} |")
    lines += [f"\n{json.dumps(row, ensure_ascii=False)}" for row in results["stb_probe"]]
    lines += ["\n" + json.dumps({key: web[key] for key in ("fontLoadMs", "features", "decompression", "families",
                                                           "metrics", "window", "browser")}, ensure_ascii=False,
                               indent=1)]
    lines += ["\n" + json.dumps([{key: value for key, value in row.items() if key != "pairs"} for row in web["kerning"]],
                                ensure_ascii=False)]
    for name in ("cdn", "msdf-time", "sizes", "fontconfig-time"):
        if name in results:
            lines.append(f"\n{name}: " + json.dumps(results[name], ensure_ascii=False, indent=1))
    (out / "tables.md").write_text("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    command, arguments = sys.argv[1], sys.argv[2:]
    {"chunks": chunks, "sizes": sizes, "deb-member": deb_member, "probe-tables": probe_tables, "cells": cells, "cdn": cdn_probe,
     "report": report}[command](*arguments)
