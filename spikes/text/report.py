import json
import sys
from pathlib import Path

TARGETS = ["wasm32", "aarch64-android", "x86_64-linux"]
ROWS = [
    ("baseline", "baseline", "driver scaffolding only (arena, atlas packer, sample text)"),
    ("stb_truetype", "raster", "rasterise into atlas"),
    ("freetype-tt", "raster", "rasterise into atlas, no hinting"),
    ("freetype-tt-autofit", "raster", "rasterise, light auto-hinting"),
    ("freetype-tt-bytecode", "raster", "rasterise, bytecode hinting"),
    ("freetype-tt-cff", "raster", "rasterise, no hinting, CFF driver linked"),
    ("freetype-ui", "raster", "rasterise, bytecode hinting, autofit + CFF linked"),
    ("freetype-stock", "raster", "rasterise, default build"),
    ("libunibreak", "break", "UAX #14 line + grapheme breaks"),
    ("kb_text_shape", "break", "line + grapheme breaks (segmentation only)"),
    ("kb_text_shape", "shape", "shape the sample string"),
    ("sheenbidi", "bidi", "UAX #9 paragraph + line runs"),
    ("harfbuzz-tiny", "shape", "shape the sample string"),
    ("harfbuzz-lean", "shape", "shape the sample string"),
    ("harfbuzz-stock", "shape", "shape the sample string"),
]


def kib(value):
    return f"{value / 1024:.1f}"


def find(sizes, library, kind, driver, target):
    for row in sizes:
        if row["library"] == library and row["kind"] == kind and row["driver"] == driver and row["target"] == target:
            return row
    return None


def headline(sizes, kind):
    lines = ["| library | use | " + " | ".join(f"{target} stripped | {target} gz" for target in TARGETS) + " |",
             "|---|---|" + "---:|---:|" * len(TARGETS)]
    seen = set()
    for library, driver, about in ROWS:
        if kind == "full":
            if library in seen or library == "baseline":
                continue
            seen.add(library)
            driver = ""
            about = "whole public API exported"
        cells = []
        for target in TARGETS:
            row = find(sizes, library, kind if library != "baseline" else "driver", driver, target)
            cells += [kib(row["stripped"]), kib(row["gzip"])] if row else ["–", "–"]
        lines.append(f"| {library} | {about} | " + " | ".join(cells) + " |")
    return "\n".join(lines)


def detail(sizes):
    lines = ["| library | build | target | code | rodata | data | bss | stripped | gz | br | libc imports |",
             "|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|"]
    for row in sorted(sizes, key=lambda item: (item["library"], item["kind"], item["driver"],
                                               TARGETS.index(item["target"]))):
        build = row["kind"] if not row["driver"] else f"driver {row['driver']}"
        lines.append(f"| {row['library']} | {build} | {row['target']} | {kib(row['code'])} | {kib(row['rodata'])} | "
                     f"{row['data']} | {row['bss']} | {kib(row['stripped'])} | {kib(row['gzip'])} | "
                     f"{kib(row['brotli'])} | {len(row['undefined'])} |")
    return "\n".join(lines)


def imports(sizes):
    lines = ["| library | build | wasm32 imports (libc left undefined) |", "|---|---|---|"]
    for library, driver, _ in ROWS:
        row = find(sizes, library, "driver", driver, "wasm32")
        if row:
            names = ", ".join(row["undefined"]) or "none"
            lines.append(f"| {library} | {driver} | {names} |")
    return "\n".join(lines)


def ram(rows):
    lines = ["| library | driver | font | px | peak live B | arena high-water B | allocations | live after setup B | "
             "live at end B | peak stack B | result |",
             "|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|"]
    for row in rows:
        lines.append(f"| {row['library']} | {row['driver']} | {row['font']} | {row['pixel_height']} | "
                     f"{row['peak_live']} | {row['high_water']} | {row['allocations']} | {row['setup_live']} | "
                     f"{row['end_live']} | {row['stack']} | {row['result']} |")
    return "\n".join(lines)


def fonts(rows):
    lines = ["| font | subset profile | glyphs | raw | gz | br | woff2 |", "|---|---|---:|---:|---:|---:|---:|"]
    for row in rows:
        woff2 = kib(row["woff2"]) if row["woff2"] else "–"
        glyphs = row["glyphs"] if row["glyphs"] else "–"
        lines.append(f"| {row['font']} | {row['profile']} | {glyphs} | {kib(row['raw'])} | {kib(row['gzip'])} | "
                     f"{kib(row['brotli'])} | {woff2} |")
    return "\n".join(lines)


def quality(entries):
    lines = ["| font | rasteriser | px | solid share of inked pixels |", "|---|---|---:|---:|"]
    for entry in entries:
        for row in entry["metrics"]:
            lines.append(f"| {entry['font']} | {row['mode']} | {row['size']} | {row['solid_share']} |")
    lines += ["", "| font | px | glyphs | inked pixels | stb vs FreeType unhinted: mean abs difference per inked pixel "
                  "(0-255) | maximum |", "|---|---:|---:|---:|---:|---:|"]
    for entry in entries:
        for row in entry["glyph_comparison"]:
            lines.append(f"| {entry['font']} | {row['size']} | {row['glyphs']} | {row['inked_pixels']} | "
                         f"{row['mean_difference_per_inked_pixel']} | {row['maximum_difference']} |")
    return "\n".join(lines)


def main():
    results = json.loads(Path(sys.argv[1]).read_text())
    sections = [
        ("Driver builds (only what the driver reaches), KiB", headline(results["sizes"], "driver")),
        ("Full builds (whole public API exported), KiB", headline(results["sizes"], "full")),
        ("Every artifact, sections in KiB, data/bss in bytes", detail(results["sizes"])),
        ("libc surface of the driver builds", imports(results["sizes"])),
        ("Library-owned heap and stack per run (x86-64 host build)", ram(results["ram"])),
        ("Fonts", fonts(results["fonts"])),
        ("Rasteriser output compared", quality(results["quality"])),
    ]
    text = "\n\n".join(f"### {title}\n\n{body}" for title, body in sections) + "\n"
    Path(sys.argv[2]).write_text(text)


if __name__ == "__main__":
    main()
