"""Helpers for run.sh: subset fonts, build every binary, measure and write the report tables."""

import gzip
import json
import os
import pathlib
import subprocess
import sys

import brotli
from fontTools.ttLib import TTFont

SPIKE = pathlib.Path(__file__).resolve().parent
REPO = pathlib.Path(os.environ["JUI_MSDF_REPO"]).resolve()
CACHE = pathlib.Path(os.environ["JUI_MSDF_CACHE"]).resolve()
FONTS = CACHE / "fonts"
BUILD = CACHE / "build"
OUT = CACHE / "out"
STB = CACHE / "src" / "stb"
LLVM = pathlib.Path(os.environ.get("JUI_MSDF_LLVM_BIN", "/usr/lib/llvm-22/bin"))
CLANG = str(LLVM / "clang")
JOBS = int(os.environ.get("JUI_MSDF_JOBS", "8"))

FULL_UNICODES = [
    "U+0020-007E", "U+00A0-017F", "U+0370-03FF", "U+0400-04FF", "U+2010-2027", "U+2030-203A", "U+20AC",
    "U+20B4", "U+20BD", "U+2116", "U+2122", "U+2190-2193", "U+2212", "U+FFFD",
]
BULGARIAN_UNICODES = [
    "U+0020-007E", "U+0410-044F", "U+0401", "U+0451", "U+040D", "U+045D", "U+2013", "U+2014", "U+2018", "U+2019",
    "U+201C", "U+201D", "U+201E", "U+2026", "U+20AC", "U+2116", "U+00A0", "U+00AB", "U+00BB", "U+00B0", "U+00A9",
]
KERN_ONLY = ["--layout-features=kern", "--no-hinting", "--desubroutinize", "--name-IDs=1,2"]
CHARSET_ANCHOR = "        cps.push(0x20AC); // Euro\n"
CHARSET_EXTRA = (
    "        push_range(0x0370, 0x03FF, &mut cps);\n"
    "        push_range(0x2030, 0x203A, &mut cps);\n"
    "        cps.extend_from_slice(&[0x20B4, 0x20BD, 0x2116, 0x2212, 0xFFFD]);\n"
)


def run(command, **options):
    return subprocess.run([str(part) for part in command], check=True, **options)


def compressed(payload):
    return {"raw": len(payload), "gzip": len(gzip.compress(payload, 9, mtime=0)),
            "brotli": len(brotli.compress(payload, quality=11))}


def subset_font(name, unicodes):
    target = FONTS / f"{name}.ttf"
    run([sys.executable, "-I", "-m", "fontTools.subset", FONTS / "NotoSans-Regular-unhinted.ttf",
         "--unicodes=" + ",".join(unicodes), f"--output-file={target}", "--notdef-outline", "--recalc-bounds"]
        + KERN_ONLY)
    return target


def fonts():
    subset_font("noto-subset", FULL_UNICODES)
    subset_font("noto-bg", BULGARIAN_UNICODES)


def patch_charset(path):
    path = pathlib.Path(path)
    text = path.read_text()
    if CHARSET_ANCHOR not in text:
        sys.exit("lui-fontc charset.rs changed: the Euro anchor line is gone")
    path.write_text(text.replace(CHARSET_ANCHOR, CHARSET_ANCHOR + CHARSET_EXTRA))




TARGETS = {"wasm32": "wasm32-unknown-unknown", "arm64": "aarch64-linux-android29", "x86-64": "x86_64-linux-gnu"}
GENERATOR = ["msdf_math.c", "msdf_shape.c", "msdf_distance.c", "msdf_field.c", "msdf_correct.c"]
GLUE = ["msdf_glyph.c", "msdf_outline.c"]
PARSER = ["stb_impl.c"]
SIZE_PARTS = {"baseline": [], "parser": PARSER, "generator": GENERATOR, "total": GENERATOR + GLUE + PARSER}
SIZE_DRIVERS = {"baseline": "size_baseline.c", "parser": "size_parser.c", "generator": "size_generator.c",
                "total": "size_glyph.c"}
COMMON_FLAGS = ["-std=c11", "-ffp-contract=off", "-fno-math-errno", f"-I{SPIKE}", f"-I{SPIKE / 'drivers'}",
                f"-I{STB}"]
SIZE_FLAGS = ["-Os", "-flto", "-ffunction-sections", "-fdata-sections", "-fno-unwind-tables",
              "-fno-asynchronous-unwind-tables", "-fno-stack-protector", "-DNDEBUG", "-nostdlibinc", "-w"]
RUNTIME_EXPORTS = ["jui_font_buffer", "jui_font_capacity", "jui_font_open", "jui_glyph_for", "jui_glyph_render",
                   "jui_glyph_box", "jui_tile_pixels", "jui_glyph_segments", "jui_arena_peak", "jui_scratch_bytes"]
OPTIMISATIONS = ["-Os", "-O2"]
SCREEN_GLYPHS = 80
SCREEN_TEXT = """Поръчка № 1024, маса 7
Сервитьор: Иван Петров
Кафе еспресо, 2 бр. – 4,80 €
Бира „Светла“ 0,5 л, 3 бр. – 10,50 €
Шопска салата – 7,90 €
Домашна баница със сирене – 5,60 €
Общо: 28,80 € (с ДДС)
Плащане: в брой или с карта
Отказ  Потвърди  Добави бележка…
Събота, 14 декември 2026 г., 21:45 ч.
Въпроси? Обадете се на 0888 123 456
Меню онлайн: example.com/menu (QR код)
Юли, Щастливи часове, Жълт ЯНТАР"""
LUI_LABEL = "LUI_fontc_(fdsm)_fixed"
CLIENT_LABEL = "client_C_generator"
WGSL = REPO / "spikes" / "lui" / "quad_msdf.wgsl"
COVERAGE_SIZES = [12, 14, 16, 24, 28, 32, 48]


def output_of(command):
    return run(command, stdout=subprocess.PIPE, text=True).stdout


def json_lines(text):
    return [json.loads(line) for line in text.splitlines() if line.startswith("{")]


def mapped_glyphs(font_path):
    font = TTFont(font_path)
    order = {name: index for index, name in enumerate(font.getGlyphOrder())}
    return sorted({order[name] for name in font.getBestCmap().values()})


def screen_glyphs(font_path):
    font = TTFont(font_path)
    order = {name: index for index, name in enumerate(font.getGlyphOrder())}
    cmap = font.getBestCmap()
    chosen = []
    for character in SCREEN_TEXT:
        glyph = order[cmap[ord(character)]] if not character.isspace() else None
        if glyph is not None and glyph not in chosen:
            chosen.append(glyph)
    if len(chosen) < SCREEN_GLYPHS:
        sys.exit(f"screen text has only {len(chosen)} distinct glyphs")
    return chosen[:SCREEN_GLYPHS]


def glyph_sets():
    sets = {"full-all": (FONTS / "noto-subset.ttf", mapped_glyphs(FONTS / "noto-subset.ttf")),
            "bg-all": (FONTS / "noto-bg.ttf", mapped_glyphs(FONTS / "noto-bg.ttf")),
            "bg-screen": (FONTS / "noto-bg.ttf", screen_glyphs(FONTS / "noto-bg.ttf"))}
    for name, (_, glyphs) in sets.items():
        (BUILD / f"glyphs-{name}.txt").write_text("\n".join(str(glyph) for glyph in glyphs) + "\n")
    return sets


def lui_glyph_lines(label, metrics):
    meta = metrics["atlas"]
    lines = [f"{label} {meta['width']} {meta['height']} {meta['glyph_px']} {meta['px_distance_range']}"]
    for glyph, entry in sorted(metrics["glyphs"].items(), key=lambda item: int(item[0])):
        rect, plane = entry["atlas_rect"], entry["plane_bounds"]
        if plane is None:
            continue
        right = plane["left"] + rect["w"] / meta["glyph_px"]
        top = plane["bottom"] + rect["h"] / meta["glyph_px"]
        lines.append(f"{glyph} {rect['x']} {rect['y']} {rect['w']} {rect['h']} "
                     f"{plane['left']} {plane['bottom']} {right} {top}")
    return "\n".join(lines) + "\n"


def lui_prepare(directory):
    from PIL import Image
    directory = pathlib.Path(directory)
    metrics = json.loads((directory / "metrics.json").read_text())
    target = OUT / "variant-lui"
    target.mkdir(parents=True, exist_ok=True)
    (target / "atlas.rgb").write_bytes(Image.open(directory / "atlas.png").convert("RGB").tobytes())
    (target / "glyphs.txt").write_text(lui_glyph_lines(LUI_LABEL, metrics))


def compile_object(source, output, flags):
    output.parent.mkdir(parents=True, exist_ok=True)
    run([CLANG] + flags + ["-c", source, "-o", output])
    return output


def link(output, objects, flags):
    output.parent.mkdir(parents=True, exist_ok=True)
    run([CLANG] + [str(item) for item in objects] + flags + ["-o", output])
    return output


def size_flags(target):
    flags = [f"--target={TARGETS[target]}"] + COMMON_FLAGS + SIZE_FLAGS
    return flags + (["-fvisibility=default"] if target == "wasm32" else ["-fPIC"])


def size_link_flags(target, output):
    flags = [f"--target={TARGETS[target]}", "-Os", "-flto", "-nostdlib", "-fuse-ld=lld"]
    if target == "wasm32":
        return flags + ["-Wl,--no-entry", "-Wl,--gc-sections", "-Wl,--allow-undefined", "-Wl,--export=jui_text_run",
                        f"-Wl,-Map={output}.map"]
    return flags + ["-shared", "-Wl,--gc-sections", "-Wl,--build-id=none", "-Wl,--hash-style=gnu",
                    f"-Wl,--version-script={BUILD / 'export.map'}"]


def size_build(job):
    target, part = job
    directory = BUILD / "size" / target / part
    sources = [SPIKE / "drivers" / SIZE_DRIVERS[part]] + [SPIKE / name for name in SIZE_PARTS[part]]
    objects = [compile_object(source, directory / (source.stem + ".o"), size_flags(target)) for source in sources]
    suffix = ".wasm" if target == "wasm32" else ".so"
    return {"target": target, "part": part,
            "path": link(directory / f"{part}{suffix}", objects, size_link_flags(target, directory / part))}


def runtime_build(optimisation):
    directory = BUILD / "wasm" / optimisation.strip("-")
    flags = ["--target=wasm32-unknown-unknown", optimisation, "-flto", "-nostdlibinc", "-fvisibility=default",
             "-ffunction-sections", "-fdata-sections"] + COMMON_FLAGS
    sources = [SPIKE / "drivers" / "runtime.c"] + [SPIKE / name for name in GENERATOR + GLUE + PARSER]
    objects = [compile_object(source, directory / (source.stem + ".o"), flags + (["-w"] if source.name in PARSER
                                                                                   else ["-Wall", "-Wextra",
                                                                                         "-Werror"]))
               for source in sources]
    exports = [f"-Wl,--export={name}" for name in RUNTIME_EXPORTS]
    return link(directory / "runtime.wasm", objects,
                ["--target=wasm32-unknown-unknown", optimisation, "-flto", "-nostdlib", "-fuse-ld=lld",
                 "-Wl,--no-entry", "-Wl,--gc-sections", "-Wl,-z,stack-size=65536"] + exports)


def host_build(name, compile_flags):
    directory = BUILD / "host" / name
    sources = [SPIKE / "drivers" / "runtime.c", SPIKE / "tools" / "host_main.c"]
    sources += [SPIKE / item for item in GENERATOR + GLUE + PARSER]
    objects = [compile_object(source, directory / (source.stem + ".o"), COMMON_FLAGS + compile_flags +
                              (["-w"] if source.name in PARSER else ["-Wall", "-Wextra", "-Werror"]))
               for source in sources]
    return link(directory / "host", objects, compile_flags + ["-lm"])


def tool_build(name, source, flags):
    return link(BUILD / "tools" / name, [source], ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", f"-I{STB}"]
                + flags + ["-lm"])


def build():
    from concurrent.futures import ThreadPoolExecutor
    BUILD.mkdir(parents=True, exist_ok=True)
    (BUILD / "export.map").write_text("{ global: jui_text_run; local: *; };\n")
    jobs = [(target, part) for target in TARGETS for part in SIZE_PARTS]
    with ThreadPoolExecutor(JOBS) as pool:
        sizes = list(pool.map(size_build, jobs))
        runtimes = dict(zip(OPTIMISATIONS, pool.map(runtime_build, OPTIMISATIONS)))
        hosts = dict(zip(OPTIMISATIONS, pool.map(lambda level: host_build(level.strip("-"), [level]),
                                                  OPTIMISATIONS)))
    hosts["fma"] = host_build("fma", ["-O2", "-march=x86-64-v3", "-ffp-contract=fast"])
    tools = {"compare": tool_build("compare", REPO / "spikes" / "lui" / "compare.c", []),
             "kern_dump": tool_build("kern_dump", SPIKE / "tools" / "kern_dump.c", [])}
    manifest = {"sizes": [dict(item, path=str(item["path"])) for item in sizes],
                "runtimes": {key: str(value) for key, value in runtimes.items()},
                "hosts": {key: str(value) for key, value in hosts.items()},
                "tools": {key: str(value) for key, value in tools.items()}}
    (BUILD / "manifest.json").write_text(json.dumps(manifest, indent=1))


def read_dump(path):
    import struct
    import numpy
    data, offset, tiles = path.read_bytes(), 0, {}
    while offset < len(data):
        glyph, width, height, advance, result = struct.unpack_from("<5i", data, offset)
        planes = struct.unpack_from("<4d", data, offset + 20)
        offset += 52
        pixels = numpy.frombuffer(data, numpy.uint8, width * height * 3, offset).reshape(height, width, 3)
        offset += width * height * 3
        tiles[glyph] = {"width": width, "height": height, "advance": advance, "result": result, "planes": planes,
                        "pixels": pixels}
    return tiles


def dump_all(manifest, sets):
    dumps = {}
    for set_name in ["full-all", "bg-all"]:
        font, _ = sets[set_name]
        glyphs = BUILD / f"glyphs-{set_name}.txt"
        for name, program in manifest["hosts"].items():
            target = OUT / f"dump-{set_name}-host-{name}.bin"
            dumps[(set_name, "x86-64 " + name)] = (target, json_lines(output_of([program, font, glyphs, "dump",
                                                                                   target]))[0])
        for name, module in manifest["runtimes"].items():
            target = OUT / f"dump-{set_name}-wasm-{name.strip('-')}.bin"
            dumps[(set_name, "wasm32 " + name)] = (target, json_lines(output_of(
                ["node", SPIKE / "tools" / "run_wasm.mjs", module, font, glyphs, "dump", target]))[0])
    return dumps


def determinism(dumps):
    rows = []
    for set_name in ["full-all", "bg-all"]:
        reference_path, _ = dumps[(set_name, "x86-64 -O2")]
        reference = read_dump(reference_path)
        for (name_set, build_name), (path, info) in dumps.items():
            if name_set != set_name:
                continue
            tiles = read_dump(path)
            differing = sum(1 for glyph, tile in tiles.items()
                            if tile["pixels"].tobytes() != reference[glyph]["pixels"].tobytes()
                            or tile["planes"] != reference[glyph]["planes"])
            rows.append({"set": set_name, "build": build_name, "glyphs": len(tiles), "failures": info["failures"],
                         "identical_file": path.read_bytes() == reference_path.read_bytes(),
                         "glyphs_differing": differing})
    return rows


def lui_tiles():
    from PIL import Image
    import numpy
    metrics = json.loads(sorted(OUT.glob("lui-noto-32-4/metrics.json"))[0].read_text())
    atlas = numpy.asarray(Image.open(OUT / "lui-noto-32-4" / "atlas.png").convert("RGB"))
    tiles = {}
    for glyph, entry in metrics["glyphs"].items():
        rect = entry["atlas_rect"]
        if entry["plane_bounds"] is None:
            continue
        tiles[int(glyph)] = {"rect": rect, "pixels": atlas[rect["y"]:rect["y"] + rect["h"],
                                                           rect["x"]:rect["x"] + rect["w"]]}
    return metrics, atlas.shape, tiles


def field_difference(mine, glyph_names):
    import numpy
    metrics, shape, reference = lui_tiles()
    deltas, medians, mismatched, per_glyph = [], [], [], []
    for glyph, tile in reference.items():
        own = mine[glyph]
        if (own["width"], own["height"]) != (tile["rect"]["w"], tile["rect"]["h"]):
            mismatched.append(glyph)
            continue
        delta = numpy.abs(own["pixels"].astype(int) - tile["pixels"].astype(int)).reshape(-1, 3)
        median_delta = numpy.abs(numpy.median(own["pixels"].astype(int), axis=2) -
                                 numpy.median(tile["pixels"].astype(int), axis=2)).reshape(-1)
        deltas.append(delta)
        medians.append(median_delta)
        if delta.max() > 1:
            per_glyph.append({"glyph": glyph, "name": glyph_names[glyph], "max_channel": int(delta.max()),
                              "max_median": int(median_delta.max()),
                              "texels_over_1": int((delta.max(axis=1) > 1).sum())})
    delta, median_delta = numpy.concatenate(deltas), numpy.concatenate(medians)
    texel_max = delta.max(axis=1)
    return {"tiles": len(deltas), "size_mismatches": mismatched, "texels": int(len(delta)),
            "identical_texels": float((texel_max == 0).mean()), "within_one": float((texel_max <= 1).mean()),
            "texels_over_one": int((texel_max > 1).sum()),
            "channel_mean": [round(float(value), 5) for value in delta.mean(axis=0)],
            "channel_max": [int(value) for value in delta.max(axis=0)],
            "median_mean": round(float(median_delta.mean()), 5), "median_max": int(median_delta.max()),
            "median_over_one": int((median_delta > 1).sum()), "glyphs_over_one": per_glyph,
            "lui_atlas": [int(shape[1]), int(shape[0])]}


def client_variant(mine):
    import numpy
    metrics, shape, reference = lui_tiles()
    atlas = numpy.zeros(shape, numpy.uint8)
    meta = metrics["atlas"]
    lines = [f"{CLIENT_LABEL} {meta['width']} {meta['height']} {meta['glyph_px']} {meta['px_distance_range']}"]
    for glyph in sorted(reference):
        rect, own = reference[glyph]["rect"], mine[glyph]
        atlas[rect["y"]:rect["y"] + rect["h"], rect["x"]:rect["x"] + rect["w"]] = own["pixels"]
        left, bottom, right, top = own["planes"]
        lines.append(f"{glyph} {rect['x']} {rect['y']} {rect['w']} {rect['h']} "
                     f"{left!r} {bottom!r} {right!r} {top!r}")
    target = OUT / "variant-client"
    target.mkdir(parents=True, exist_ok=True)
    (target / "atlas.rgb").write_bytes(atlas.tobytes())
    (target / "glyphs.txt").write_text("\n".join(lines) + "\n")
    return target


def next_power_of_two(value):
    result = 1
    while result < value:
        result *= 2
    return result


def shelf_layout(boxes):
    import math
    area = sum((width + 1) * (height + 1) for width, height, _ in boxes)
    width = max(64, next_power_of_two(math.ceil(math.sqrt(area) * 1.15)))
    cursor_x = cursor_y = 1
    shelf, placed = 0, []
    for box_width, box_height, key in sorted(boxes, key=lambda box: (box[1], box[0]), reverse=True):
        if cursor_x + box_width + 1 > width:
            cursor_x, cursor_y, shelf = 1, cursor_y + shelf + 1, 0
        placed.append((key, cursor_x, cursor_y))
        cursor_x += box_width + 1
        shelf = max(shelf, box_height)
    return width, next_power_of_two(cursor_y + shelf + 1), placed


def shelf_pack(boxes):
    width, height, _ = shelf_layout([(box_width, box_height, None) for box_width, box_height in boxes])
    return width, height


def screen_atlas_image(sets, path):
    import numpy
    from PIL import Image
    tiles = read_dump(OUT / "dump-bg-all-host--O2.bin")
    boxes = [(tiles[glyph]["width"], tiles[glyph]["height"], glyph) for glyph in sets["bg-screen"][1]
             if tiles[glyph]["width"]]
    width, height, placed = shelf_layout(boxes)
    atlas = numpy.zeros((height, width, 3), numpy.uint8)
    for glyph, column, row in placed:
        tile = tiles[glyph]["pixels"]
        atlas[row:row + tile.shape[0], column:column + tile.shape[1]] = tile
    Image.fromarray(atlas).save(path, format="PNG", optimize=True)
    return {"width": width, "height": height, "png_bytes": path.stat().st_size}


def coverage_boxes(font_path, glyphs, pixel_size):
    import numpy
    font = TTFont(font_path)
    glyf, order = font["glyf"], font.getGlyphOrder()
    scale = numpy.float32(pixel_size) / numpy.float32(font["head"].unitsPerEm)
    boxes = []
    for glyph in glyphs:
        outline = glyf[order[glyph]]
        if not hasattr(outline, "xMin") or outline.numberOfContours == 0:
            continue
        left = int(numpy.floor(numpy.float32(outline.xMin) * scale))
        right = int(numpy.ceil(numpy.float32(outline.xMax) * scale))
        top = int(numpy.floor(numpy.float32(-outline.yMax) * scale))
        bottom = int(numpy.ceil(numpy.float32(-outline.yMin) * scale))
        if right > left and bottom > top:
            boxes.append((right - left, bottom - top))
    return boxes


def coverage_pack(boxes):
    best = None
    for width in [64 * 2 ** step for step in range(7)]:
        cursor_x, cursor_y, shelf = 1, 1, 0
        for box_width, box_height in sorted(boxes, key=lambda box: (box[1], box[0]), reverse=True):
            if cursor_x + box_width + 1 > width:
                cursor_y, cursor_x, shelf = cursor_y + shelf + 1, 1, 0
            cursor_x += box_width + 1
            shelf = max(shelf, box_height)
        height = next_power_of_two(cursor_y + shelf + 1)
        if height <= width * 2 and (best is None or width * height < best[0] * best[1]):
            best = (width, height)
    return best


def atlases(sets, tiles_by_set):
    rows = []
    for set_name in ["bg-screen", "bg-all", "full-all"]:
        font, glyphs = sets[set_name]
        tiles = tiles_by_set["bg-all" if set_name.startswith("bg") else "full-all"]
        boxes = [(tiles[glyph]["width"], tiles[glyph]["height"]) for glyph in glyphs if tiles[glyph]["width"]]
        width, height = shelf_pack(boxes)
        row = {"set": set_name, "glyphs": len(glyphs), "inked": len(boxes), "msdf_atlas": [width, height],
               "msdf_rgba8": width * height * 4, "msdf_area": sum(w * h for w, h in boxes), "coverage": []}
        for size in COVERAGE_SIZES:
            cover = coverage_boxes(font, glyphs, size)
            cover_width, cover_height = coverage_pack(cover)
            row["coverage"].append({"px": size, "area": sum(w * h for w, h in cover),
                                    "atlas": [cover_width, cover_height], "r8": cover_width * cover_height})
        rows.append(row)
    return rows


def timings(manifest, sets):
    rows = []
    for set_name in ["bg-screen", "bg-all", "full-all"]:
        font, _ = sets[set_name]
        glyphs = BUILD / f"glyphs-{set_name}.txt"
        for level in OPTIMISATIONS:
            native = json_lines(output_of([manifest["hosts"][level], font, glyphs, "time", set_name]))[0]
            wasm = json_lines(output_of(["node", SPIKE / "tools" / "run_wasm.mjs", manifest["runtimes"][level],
                                         font, glyphs, "time", set_name]))[0]
            rows.append(dict(native, build=f"x86-64 {level}"))
            rows.append(dict(wasm, build=f"wasm32 {level} (node {output_of(['node', '--version']).strip()})"))
    return rows


def size_rows(manifest):
    rows = []
    for item in manifest["sizes"]:
        path = pathlib.Path(item["path"])
        stripped = path.with_suffix(path.suffix + ".stripped")
        run([LLVM / "llvm-strip", "--strip-all", "-o", stripped, path])
        payload = stripped.read_bytes()
        undefined = output_of([LLVM / "llvm-nm", "-u"] + (["-D"] if path.suffix == ".so" else []) + [path]).split()
        rows.append(dict(item, path=str(path.relative_to(BUILD)), stripped=len(payload),
                         gzip=len(gzip.compress(payload, 9, mtime=0)), brotli=len(brotli.compress(payload, quality=11)),
                         undefined=sorted(name for name in undefined if name not in ("U", "w", "v"))))
    return rows


def kerning_reference(font_path):
    font = TTFont(font_path)
    order = font.getGlyphOrder()
    index = {name: position for position, name in enumerate(order)}
    mapped = sorted({index[name] for name in font.getBestCmap().values()})
    lookups = [[table.ExtSubTable if lookup.LookupType == 9 else table for table in lookup.SubTable]
               for lookup in font["GPOS"].table.LookupList.Lookup]
    pairs = {}
    for first in mapped:
        for second in mapped:
            total = sum(next((value for value in (pair_value(table, order[first], order[second])
                                                  for table in tables) if value is not None), 0)
                        for tables in lookups)
            if total:
                pairs[(first, second)] = total
    return pairs


def pair_value(table, first, second):
    if first not in table.Coverage.glyphs:
        return None
    if table.Format == 1:
        records = table.PairSet[table.Coverage.glyphs.index(first)].PairValueRecord
        match = next((record for record in records if record.SecondGlyph == second), None)
        return None if match is None else getattr(match.Value1, "XAdvance", 0) if match.Value1 else 0
    first_class = table.ClassDef1.classDefs.get(first, 0) if table.ClassDef1 else 0
    second_class = table.ClassDef2.classDefs.get(second, 0) if table.ClassDef2 else 0
    value = table.Class1Record[first_class].Class2Record[second_class].Value1
    return getattr(value, "XAdvance", 0) if value else 0


def kerning_check(manifest):
    rows = []
    for name in ["noto-subset", "noto-bg"]:
        font = FONTS / f"{name}.ttf"
        stb_pairs = {}
        for line in output_of([manifest["tools"]["kern_dump"], font]).splitlines():
            first, second, value = map(int, line.split())
            stb_pairs[(first, second)] = value
        reference = kerning_reference(font)
        keys = set(stb_pairs) | set(reference)
        rows.append({"font": name, "stb_pairs": len(stb_pairs), "reference_pairs": len(reference),
                     "mismatches": sum(1 for key in keys if stb_pairs.get(key, 0) != reference.get(key, 0))})
    return rows


def font_rows():
    rows = []
    for name in ["noto-subset", "noto-bg"]:
        path = FONTS / f"{name}.ttf"
        font = TTFont(path)
        maxp = font["maxp"]
        tables = {tag: len(font.reader[tag]) for tag in sorted(font.reader.keys())}
        rows.append(dict(compressed(path.read_bytes()), font=name, glyphs=maxp.numGlyphs,
                         codepoints=len(font.getBestCmap()), units_per_em=font["head"].unitsPerEm,
                         max_points=maxp.maxPoints, max_contours=maxp.maxContours,
                         max_composite_points=maxp.maxCompositePoints,
                         max_composite_contours=maxp.maxCompositeContours, tables=tables))
    return rows


def scratch_bound(font_rows_list, tiles_by_set):
    rows = []
    for font, set_name in zip(font_rows_list, ["full-all", "bg-all"]):
        points = max(font["max_points"], font["max_composite_points"])
        contours = max(font["max_contours"], font["max_composite_contours"])
        tiles = tiles_by_set[set_name]
        rows.append({"font": font["font"], "segment_bound": points + 2 * contours,
                     "largest_tile": max((tile["width"] * tile["height"], tile["width"], tile["height"])
                                         for tile in tiles.values())})
    return rows


def measure():
    manifest = json.loads((BUILD / "manifest.json").read_text())
    sets = glyph_sets()
    dumps = dump_all(manifest, sets)
    tiles_by_set = {name: read_dump(dumps[(name, "x86-64 -O2")][0]) for name in ["full-all", "bg-all"]}
    names = TTFont(FONTS / "noto-subset.ttf").getGlyphOrder()
    client = client_variant(tiles_by_set["full-all"])
    compare = json_lines(output_of([manifest["tools"]["compare"], FONTS / "noto-subset.ttf", OUT,
                                    OUT / "variant-lui", client]))
    fonts_list = font_rows()
    results = {
        "toolchain": {"clang": output_of([CLANG, "--version"]).splitlines()[0],
                      "node": output_of(["node", "--version"]).strip(),
                      "lui_fontc_commit": (OUT / "lui-fontc-commit.txt").read_text().strip()},
        "fonts": fonts_list,
        "kerning": kerning_check(manifest),
        "sizes": size_rows(manifest),
        "wgsl": dict(compressed(WGSL.read_bytes()), file=str(WGSL.relative_to(REPO))),
        "dumps": {f"{key[0]} {key[1]}": info for key, info in dumps.items()},
        "determinism": determinism(dumps),
        "field": field_difference(tiles_by_set["full-all"], names),
        "compare": compare,
        "screen_text": SCREEN_TEXT,
        "atlases": atlases(sets, tiles_by_set),
        "scratch": scratch_bound(fonts_list, tiles_by_set),
        "timings": timings(manifest, sets),
    }
    (OUT / "results.json").write_text(json.dumps(results, indent=1, default=str))


def kib(value):
    return f"{value / 1024:.1f}"


def size_table(results):
    by_key = {(row["target"], row["part"]): row for row in results["sizes"]}
    lines = ["| target | part | stripped | gzip -9 | brotli 11 | undefined symbols |", "|---|---|---:|---:|---:|---|"]
    for target in TARGETS:
        base = by_key[(target, "baseline")]
        delta = {part: {key: by_key[(target, part)][key] - base[key] for key in ["stripped", "gzip", "brotli"]}
                 for part in ["parser", "generator", "total"]}
        delta["glue (total − parser − generator)"] = {key: delta["total"][key] - delta["parser"][key] -
                                                      delta["generator"][key] for key in delta["total"]}
        for part, values in delta.items():
            undefined = by_key.get((target, part), {}).get("undefined", [])
            lines.append(f"| {target} | {part} | {values['stripped']:,} | {values['gzip']:,} | {values['brotli']:,} | "
                         f"{' '.join(undefined) or ('none' if (target, part) in by_key else '')} |")
    return lines


def scratch_lines(results):
    native = results["dumps"]["full-all x86-64 -O2"][1]
    wasm = results["dumps"]["full-all wasm32 -Os"][1]
    lines = ["| part | x86-64 bytes |", "|---|---:|"]
    for key in ["shape_bytes", "tile_bytes", "pixel_bytes", "outline_bytes", "arena_bytes", "font_info_bytes"]:
        lines.append(f"| {key.replace('_bytes', '')} | {native[key]:,} |")
    lines.append(f"| **job + tile pixels** | **{native['scratch_bytes']:,}** (wasm32: {wasm['scratch_bytes']:,}) |")
    lines.append("")
    lines.append(f"stb arena peak {native['arena_peak']:,} B; largest tile {native['max_texels']:,} texels; "
                 f"most segments {native['max_segments']}; wasm runtime module (-Os) {wasm['module_bytes']:,} B")
    for row in results["scratch"]:
        lines.append(f"- {row['font']}: segment bound (maxp points + 2 × contours) {row['segment_bound']}, "
                     f"largest tile {row['largest_tile'][1]}×{row['largest_tile'][2]} = {row['largest_tile'][0]}")
    return lines


def raster_lines(results):
    return [f"- stb coverage, all {row['glyphs']} glyphs at {row['device_px']} px: {row['milliseconds']:.2f} ms "
            f"({row['microseconds_per_glyph']:.2f} µs per glyph)"
            for row in results["compare"] if row["kind"] == "raster_time"]


def timing_table(results):
    lines = ["| set | build | glyphs | first pass (ms) | best pass (ms) | mean per glyph (µs) | median (µs) | "
             "slowest (µs) |", "|---|---|---:|---:|---:|---:|---:|---:|"]
    for row in results["timings"]:
        lines.append(f"| {row['set']} | {row['build']} | {row['glyphs']} | {row['first_pass_ms']:.2f} | "
                     f"{row['best_pass_ms']:.2f} | {row['mean_us']:.0f} | {row['median_us']:.0f} | "
                     f"{row['max_us']:.0f} |")
    return lines


def quality_table(results):
    rows = [row for row in results["compare"] if row["kind"] == "quality"]
    methods = list(dict.fromkeys(row["method"] for row in rows))
    lines = ["| device px | " + " | ".join(methods) + " |", "|---:|" + "---|" * len(methods)]
    for device_px in sorted({row["device_px"] for row in rows}):
        cells = []
        for method in methods:
            row = next(item for item in rows if item["device_px"] == device_px and item["method"] == method)
            cells.append(f"{row['mean_difference_vs_stb']:.2f} / {row['maximum_difference_vs_stb']} / "
                         f"{row['ink_ratio_vs_stb']:.3f} / {row['solid_share']:.3f}")
        lines.append(f"| {device_px} | " + " | ".join(cells) + " |")
    return lines


def path_table(results):
    by_key = {(row["target"], row["part"]): row for row in results["sizes"]}
    fonts = {row["font"]: row for row in results["fonts"]}
    lines = ["| path | font | parser + generator | shader (WGSL) | total |", "|---|---:|---:|---:|---:|"]
    for font_name in ["noto-bg", "noto-subset"]:
        font = fonts[font_name]
        for label, target, key, font_key in [("web, brotli", "wasm32", "brotli", "brotli"),
                                             ("native x86-64, raw", "x86-64", "stripped", "raw"),
                                             ("native arm64, raw", "arm64", "stripped", "raw")]:
            code = by_key[(target, "total")][key] - by_key[(target, "baseline")][key]
            shader = results["wgsl"][font_key]
            total = font[font_key] + code + shader
            lines.append(f"| {font_name}, {label} | {kib(font[font_key])} KiB | {kib(code)} KiB | "
                         f"{kib(shader)} KiB | **{kib(total)} KiB** |")
    return lines


def report(images):
    from PIL import Image
    images = pathlib.Path(images)
    images.mkdir(parents=True, exist_ok=True)
    results = json.loads((OUT / "results.json").read_text())
    for name in ["quality-1x", "quality-1x-zoom", "quality-2x-zoom"]:
        Image.open(OUT / f"{name}.pgm").save(images / f"{name}.png", format="PNG", optimize=True)
    picture = screen_atlas_image(glyph_sets(), images / "screen-atlas.png")
    sections = [["## Sizes (bytes over an empty driver)"] + size_table(results),
                ["## Times"] + timing_table(results) + [""] + raster_lines(results),
                ["## Scratch RAM"] + scratch_lines(results),
                ["## Quality against stb (mean |Δ| / max / ink ratio / solid share)"] + quality_table(results),
                ["## Whole text path"] + path_table(results),
                ["## Screen atlas", json.dumps(picture)],
                ["## Raw", "```json", json.dumps({key: results[key] for key in
                                                   ["fonts", "kerning", "wgsl", "determinism", "field", "atlases",
                                                    "scratch", "toolchain"]}, indent=1), "```"]]
    (OUT / "tables.md").write_text("\n\n".join("\n".join(section) for section in sections) + "\n")
    print((OUT / "tables.md").read_text())


if __name__ == "__main__":
    command, arguments = sys.argv[1], sys.argv[2:]
    {"fonts": fonts, "patch-charset": patch_charset, "lui-prepare": lui_prepare, "build": build,
     "measure": measure, "report": report}[command](*arguments)
