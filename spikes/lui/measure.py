"""Helpers for run.sh: subset fonts, patch the LUI charset, convert atlases, and write the report tables."""

import gzip
import json
import pathlib
import subprocess
import sys
import zipfile

import brotli
from fontTools.ttLib import TTFont
from PIL import Image

SUBSET_UNICODES = ",".join([
    "U+0020-007E", "U+00A0-017F", "U+0370-03FF", "U+0400-04FF", "U+2010-2027", "U+2030-203A", "U+20AC",
    "U+20B4", "U+20BD", "U+2116", "U+2122", "U+2190-2193", "U+2212", "U+FFFD",
])
KERN_ONLY = ["--layout-features=kern", "--no-hinting", "--desubroutinize", "--name-IDs=1,2"]
CHARSET_ANCHOR = "        cps.push(0x20AC); // Euro\n"
CHARSET_EXTRA = (
    "        push_range(0x0370, 0x03FF, &mut cps);\n"
    "        push_range(0x2030, 0x203A, &mut cps);\n"
    "        cps.extend_from_slice(&[0x20B4, 0x20BD, 0x2116, 0x2212, 0xFFFD]);\n"
)


def compressed(payload):
    return {"raw": len(payload), "gzip": len(gzip.compress(payload, 9, mtime=0)),
            "brotli": len(brotli.compress(payload, quality=11))}


def subset(cache):
    cache = pathlib.Path(cache)
    fonts = cache / "fonts"
    inter = fonts / "Inter-Regular.ttf"
    if not inter.exists():
        with zipfile.ZipFile(fonts / "Inter-4.1.zip") as archive:
            inter.write_bytes(archive.read("extras/ttf/Inter-Regular.ttf"))
    for name, source in [("noto", fonts / "NotoSans-Regular-unhinted.ttf"), ("inter", inter)]:
        subprocess.run([sys.executable, "-I", "-m", "fontTools.subset", str(source), f"--unicodes={SUBSET_UNICODES}",
                        f"--output-file={fonts / (name + '-subset.ttf')}", "--notdef-outline", "--recalc-bounds"]
                       + KERN_ONLY, check=True)


def patch_charset(path):
    path = pathlib.Path(path)
    text = path.read_text()
    if CHARSET_ANCHOR not in text:
        sys.exit("lui-fontc charset.rs changed: the Euro anchor line is gone")
    path.write_text(text.replace(CHARSET_ANCHOR, CHARSET_ANCHOR + CHARSET_EXTRA))


def glyph_lines(label, metrics, fixed):
    meta = metrics["atlas"]
    lines = [f"{label} {meta['width']} {meta['height']} {meta['glyph_px']} {meta['px_distance_range']}"]
    for glyph, entry in sorted(metrics["glyphs"].items(), key=lambda item: int(item[0])):
        rect, plane = entry["atlas_rect"], entry["plane_bounds"]
        if plane is None:
            continue
        right, top = plane["right"], plane["top"]
        if fixed:
            right = plane["left"] + rect["w"] / meta["glyph_px"]
            top = plane["bottom"] + rect["h"] / meta["glyph_px"]
        lines.append(f"{glyph} {rect['x']} {rect['y']} {rect['w']} {rect['h']} "
                     f"{plane['left']} {plane['bottom']} {right} {top}")
    return "\n".join(lines) + "\n"


def prepare(directory, label):
    directory = pathlib.Path(directory)
    metrics = json.loads((directory / "metrics.json").read_text())
    atlas = Image.open(directory / "atlas.png").convert("RGB")
    fixed = pathlib.Path(str(directory) + "-fixed")
    fixed.mkdir(exist_ok=True)
    for target, is_fixed, name in [(directory, False, label), (fixed, True, label + "_fixed")]:
        (target / "atlas.rgb").write_bytes(atlas.tobytes())
        (target / "glyphs.txt").write_text(glyph_lines(name, metrics, is_fixed))


def png_bytes(image, optimize):
    from io import BytesIO
    buffer = BytesIO()
    image.save(buffer, format="PNG", optimize=optimize, compress_level=9)
    return buffer.getvalue()


def font_tables(path):
    font = TTFont(path)
    sizes = {tag: font.reader.tables[tag].length for tag in font.reader.keys()}
    return {"file": pathlib.Path(path).stat().st_size, "glyphs": len(font.getGlyphOrder()),
            "codepoints": len(font.getBestCmap()), "tables": sizes,
            "outlines": sizes.get("glyf", 0) + sizes.get("loca", 0),
            "kerning_tables": sizes.get("GPOS", 0) + sizes.get("GDEF", 0) + sizes.get("kern", 0)}


def msdf_variant(directory, font_info, kerning_pairs):
    directory = pathlib.Path(directory)
    metrics = json.loads((directory / "metrics.json").read_text())
    meta = metrics["atlas"]
    image = Image.open(directory / "atlas.png").convert("RGB")
    raw = image.tobytes()
    width, height = meta["width"], meta["height"]
    tiles = [entry["atlas_rect"] for entry in metrics["glyphs"].values() if entry["atlas_rect"]["w"]]
    used = sum(rect["w"] * rect["h"] for rect in tiles)
    start, end = (float(value) for value in pathlib.Path(str(directory) + ".time").read_text().split())
    metrics_text = (directory / "metrics.json").read_bytes()
    packed_metrics = len(metrics["cmap"]) * 4 + len(metrics["glyphs"]) * 18
    png_lui = (directory / "atlas.png").read_bytes()
    png_best = png_bytes(image, True)
    return {
        "glyph_px": meta["glyph_px"], "px_range": meta["px_distance_range"], "width": width, "height": height,
        "channels": 3, "tiles": len(tiles), "fill": used / (width * height), "build_seconds": end - start,
        "raw_rgb": compressed(raw), "gpu_rgba8": width * height * 4,
        "png_lui": len(png_lui), "png_optimised": len(png_best), "png_optimised_brotli": compressed(png_best)["brotli"],
        "metrics_json": compressed(metrics_text), "metrics_packed": packed_metrics,
        "kerning_flat": kerning_pairs * 6, "kerning_font_tables": font_info["kerning_tables"],
        "log": (pathlib.Path(str(directory) + ".log")).read_text().splitlines()[:6],
    }


def read_jsonl(path):
    return [json.loads(line) for line in pathlib.Path(path).read_text().splitlines() if line.strip()]


def pgm_to_png(source, target):
    Image.open(source).save(target, format="PNG", optimize=True)


def fmt_kib(value):
    return f"{value / 1024:.1f}"


def report(cache, images):
    cache, images = pathlib.Path(cache), pathlib.Path(images)
    out = cache / "out"
    images.mkdir(parents=True, exist_ok=True)
    results = {"lui_fontc_commit": (out / "lui-fontc-commit.txt").read_text().strip(), "fonts": {}, "msdf": {},
               "coverage": {}, "quality": {}}
    for font in ["noto", "inter"]:
        info = font_tables(cache / "fonts" / f"{font}-subset.ttf")
        rows = read_jsonl(out / f"compare-{font}.jsonl")
        kerning = next(row for row in rows if row["kind"] == "kerning")
        info["mapped_glyphs"] = kerning["mapped_glyphs"]
        info["kerning_pairs"] = kerning["nonzero_pairs"]
        results["fonts"][font] = info
        results["coverage"][font] = [row for row in rows if row["kind"] == "coverage_atlas"]
        results["quality"][font] = [row for row in rows if row["kind"] == "quality"]
        for setting in ["32-4", "24-3", "16-2"]:
            results["msdf"][f"{font}-{setting}"] = msdf_variant(out / f"msdf-{font}-{setting}", info,
                                                               kerning["nonzero_pairs"])
    rows = read_jsonl(out / "compare-noto.jsonl")
    results["raster_time"] = [row for row in rows if row["kind"] == "raster_time"]
    results["png_decoder_text_bytes"] = int((out / "png-decoder-text.txt").read_text())
    naga = out / "quad_msdf.spv"
    if naga.exists():
        results["wgsl"] = {"naga": (out / "naga-version.txt").read_text().strip(), "spirv_bytes": naga.stat().st_size}
    for name in ["quality-1x", "quality-1x-zoom", "quality-2x", "quality-2x-zoom"]:
        pgm_to_png(out / f"{name}.pgm", images / f"{name}.png")
    noto_preview = Image.open(out / "msdf-noto-32-4" / "atlas.png").convert("RGB")
    noto_preview.crop((0, 0, 256, 128)).save(images / "msdf-atlas-crop.png", format="PNG", optimize=True)
    (out / "results.json").write_text(json.dumps(results, indent=1))
    lines = ["| variant | atlas | fill | raw RGB | GPU RGBA8 | PNG (lui-fontc) | PNG optimised | raw gz | raw br | "
             "metrics.json br | packed metrics | build s |", "|" + "---|" * 12]
    for key, row in results["msdf"].items():
        lines.append(f"| {key} | {row['width']}×{row['height']} | {row['fill']:.2f} | {fmt_kib(row['raw_rgb']['raw'])} | "
                     f"{fmt_kib(row['gpu_rgba8'])} | {fmt_kib(row['png_lui'])} | {fmt_kib(row['png_optimised'])} | "
                     f"{fmt_kib(row['raw_rgb']['gzip'])} | {fmt_kib(row['raw_rgb']['brotli'])} | "
                     f"{fmt_kib(row['metrics_json']['brotli'])} | {fmt_kib(row['metrics_packed'])} | "
                     f"{row['build_seconds']:.1f} |")
    lines += ["", "| font | set | px | glyphs | inked | glyph area | atlas | R8 KiB |", "|" + "---|" * 8]
    for font, rows in results["coverage"].items():
        for row in rows:
            lines.append(f"| {font} | {row['set']} | {row['device_px']} | {row['glyphs']} | {row['inked_glyphs']} | "
                         f"{row['glyph_area']} | {row['atlas_width']}×{row['atlas_height']} | "
                         f"{fmt_kib(row['atlas_width'] * row['atlas_height'])} |")
    lines += ["", "| font | scale | css px | method | mean diff vs stb | max | ink ratio | solid share |",
              "|" + "---|" * 8]
    for font, rows in results["quality"].items():
        for row in rows:
            lines.append(f"| {font} | {row['scale']}× | {row['css_px']} | {row['method']} | "
                         f"{row['mean_difference_vs_stb']:.1f} | {row['maximum_difference_vs_stb']} | "
                         f"{row['ink_ratio_vs_stb']:.3f} | {row['solid_share']:.3f} |")
    lines += ["", "| font | file | glyphs | codepoints | outlines (glyf+loca) | GPOS+GDEF+kern | nonzero kern pairs |",
              "|" + "---|" * 7]
    for font, info in results["fonts"].items():
        lines.append(f"| {font} | {info['file']} | {info['glyphs']} | {info['codepoints']} | {info['outlines']} | "
                     f"{info['kerning_tables']} | {info['kerning_pairs']} |")
    lines += ["", "| px | glyphs | ms for all | µs per glyph |", "|---|---|---|---|"]
    for row in results["raster_time"]:
        lines.append(f"| {row['device_px']} | {row['glyphs']} | {row['milliseconds']:.2f} | "
                     f"{row['microseconds_per_glyph']:.2f} |")
    lines.append(f"\nstb_image PNG-only decoder, x86-64 .text: {results['png_decoder_text_bytes']} B")
    (out / "tables.md").write_text("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    command, arguments = sys.argv[1], sys.argv[2:]
    {"subset": subset, "patch-charset": patch_charset, "prepare": prepare, "report": report}[command](*arguments)
