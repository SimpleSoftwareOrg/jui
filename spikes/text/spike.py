import gzip
import json
import os
import re
import shlex
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib
from pathlib import Path

import brotli

SPIKE = Path(__file__).resolve().parent
CACHE = Path(os.environ["JUI_TEXT_CACHE"]).resolve()
JOBS = os.environ.get("JUI_TEXT_JOBS", "8")
SRC = CACHE / "src"
FONTS = CACHE / "fonts"
BUILD = CACHE / "build"
OUT = CACHE / "out"
LLVM = Path(os.environ.get("JUI_TEXT_LLVM_BIN", "/usr/lib/llvm-22/bin"))
CLANG = "clang-22"
CLANGXX = "clang++-22"
LIBCXX_HEADERS = LLVM.parent / "include" / "c++" / "v1"
DRIVERS = SPIKE / "drivers"
TOOLS = SPIKE / "tools"

TARGETS = {
    "wasm32": "wasm32-unknown-unknown",
    "aarch64-android": "aarch64-linux-android29",
    "x86_64-linux": "x86_64-linux-gnu",
}

SIZE_FLAGS = [
    "-Os", "-flto", "-ffunction-sections", "-fdata-sections", "-fno-unwind-tables",
    "-fno-asynchronous-unwind-tables", "-fno-stack-protector", "-DNDEBUG", "-w",
]
CXX_FLAGS = ["-std=c++17", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics", "-fvisibility-inlines-hidden"]

FREETYPE_TRIM_UNDEFINE = [
    "FT_CONFIG_OPTION_ENVIRONMENT_PROPERTIES", "FT_CONFIG_OPTION_USE_LZW", "FT_CONFIG_OPTION_USE_ZLIB",
    "FT_CONFIG_OPTION_POSTSCRIPT_NAMES", "FT_CONFIG_OPTION_ADOBE_GLYPH_LIST", "FT_CONFIG_OPTION_MAC_FONTS",
    "FT_CONFIG_OPTION_GUESSING_EMBEDDED_RFORK", "FT_CONFIG_OPTION_INCREMENTAL", "FT_CONFIG_OPTION_SVG",
    "TT_CONFIG_OPTION_EMBEDDED_BITMAPS", "TT_CONFIG_OPTION_COLOR_LAYERS", "TT_CONFIG_OPTION_POSTSCRIPT_NAMES",
    "TT_CONFIG_OPTION_SFNT_NAMES", "TT_CONFIG_CMAP_FORMAT_0", "TT_CONFIG_CMAP_FORMAT_2", "TT_CONFIG_CMAP_FORMAT_6",
    "TT_CONFIG_CMAP_FORMAT_8", "TT_CONFIG_CMAP_FORMAT_10", "TT_CONFIG_CMAP_FORMAT_13", "TT_CONFIG_CMAP_FORMAT_14",
    "TT_CONFIG_CMAP_FORMAT_15", "TT_CONFIG_OPTION_BYTECODE_INTERPRETER", "TT_CONFIG_OPTION_SUBPIXEL_HINTING",
    "TT_CONFIG_OPTION_GX_VAR_SUPPORT", "TT_CONFIG_OPTION_VARC", "TT_CONFIG_OPTION_BDF", "AF_CONFIG_OPTION_CJK",
    "AF_CONFIG_OPTION_INDIC",
]
FREETYPE_TRIM_DEFINE = ["FT_CONFIG_OPTION_DISABLE_STREAM_SUPPORT", "TT_CONFIG_OPTION_GPOS_KERNING"]
FREETYPE_BYTECODE = ["TT_CONFIG_OPTION_BYTECODE_INTERPRETER", "TT_CONFIG_OPTION_SUBPIXEL_HINTING"]
FREETYPE_BASE = ["base/ftsystem.c", "base/ftinit.c", "base/ftdebug.c", "base/ftbase.c"]
FREETYPE_TT = ["sfnt/sfnt.c", "truetype/truetype.c", "smooth/smooth.c"]
FREETYPE_TT_MODULES = [("FT_Driver_ClassRec", "tt_driver_class"), ("FT_Module_Class", "sfnt_module_class"),
                       ("FT_Renderer_Class", "ft_smooth_renderer_class")]
FREETYPE_AUTOFIT_MODULES = [("FT_Module_Class", "autofit_module_class")]
FREETYPE_CFF_MODULES = [("FT_Driver_ClassRec", "cff_driver_class"), ("FT_Module_Class", "psaux_module_class"),
                        ("FT_Module_Class", "pshinter_module_class"), ("FT_Module_Class", "psnames_module_class")]
FREETYPE_STOCK_SOURCES = FREETYPE_BASE + [
    "base/" + name for name in ["ftbbox.c", "ftbdf.c", "ftbitmap.c", "ftcid.c", "ftfstype.c", "ftgasp.c", "ftglyph.c",
                                "ftgxval.c", "ftmm.c", "ftotval.c", "ftpatent.c", "ftpfr.c", "ftstroke.c", "ftsynth.c",
                                "fttype1.c", "ftwinfnt.c"]
] + ["truetype/truetype.c", "type1/type1.c", "cff/cff.c", "cid/type1cid.c", "hvf/hvf.c", "pfr/pfr.c",
     "type42/type42.c", "winfonts/winfnt.c", "pcf/pcf.c", "bdf/bdf.c", "sfnt/sfnt.c", "autofit/autofit.c",
     "pshinter/pshinter.c", "smooth/smooth.c", "raster/raster.c", "svg/svg.c", "sdf/sdf.c", "cache/ftcache.c",
     "gzip/ftgzip.c", "lzw/ftlzw.c", "bzip2/ftbzip2.c", "psaux/psaux.c", "psnames/psnames.c"]

FREETYPE_VARIANTS = {
    "freetype-tt": {
        "about": "TrueType driver, no hinting, smooth rasteriser",
        "sources": FREETYPE_BASE + FREETYPE_TT, "modules": FREETYPE_TT_MODULES,
        "define": [], "load_flags": "FT_LOAD_NO_HINTING",
    },
    "freetype-tt-bytecode": {
        "about": "+ TrueType bytecode interpreter (v40)",
        "sources": FREETYPE_BASE + FREETYPE_TT, "modules": FREETYPE_TT_MODULES,
        "define": FREETYPE_BYTECODE, "load_flags": "FT_LOAD_TARGET_NORMAL",
    },
    "freetype-tt-autofit": {
        "about": "+ autofit (light auto-hinting), no bytecode",
        "sources": FREETYPE_BASE + FREETYPE_TT + ["autofit/autofit.c"],
        "modules": FREETYPE_TT_MODULES + FREETYPE_AUTOFIT_MODULES,
        "define": [], "load_flags": "FT_LOAD_TARGET_LIGHT",
    },
    "freetype-tt-cff": {
        "about": "TrueType + CFF drivers, no hinting",
        "sources": FREETYPE_BASE + FREETYPE_TT + ["cff/cff.c", "psaux/psaux.c", "pshinter/pshinter.c",
                                                   "psnames/psnames.c"],
        "modules": FREETYPE_TT_MODULES + FREETYPE_CFF_MODULES,
        "define": [], "load_flags": "FT_LOAD_NO_HINTING",
    },
    "freetype-ui": {
        "about": "TrueType + CFF + bytecode + autofit",
        "sources": FREETYPE_BASE + FREETYPE_TT + ["autofit/autofit.c", "cff/cff.c", "psaux/psaux.c",
                                                   "pshinter/pshinter.c", "psnames/psnames.c"],
        "modules": FREETYPE_TT_MODULES + FREETYPE_AUTOFIT_MODULES + FREETYPE_CFF_MODULES,
        "define": FREETYPE_BYTECODE, "load_flags": "FT_LOAD_TARGET_NORMAL",
    },
    "freetype-stock": {
        "about": "upstream default modules and options (bundled zlib)",
        "sources": FREETYPE_STOCK_SOURCES, "modules": None, "define": [], "load_flags": "FT_LOAD_TARGET_NORMAL",
    },
}

UNIBREAK_SOURCES = ["unibreakbase.c", "unibreakdef.c", "linebreak.c", "linebreakdata.c", "linebreakdef.c",
                    "eastasianwidthdef.c", "emojidef.c", "graphemebreak.c", "wordbreak.c"]

HARFBUZZ_VARIANTS = {
    "harfbuzz-tiny": ["-DHB_TINY"],
    "harfbuzz-lean": ["-DHB_LEAN", "-DHB_NO_MT"],
    "harfbuzz-stock": ["-DHB_NO_MT"],
}


def run(command, **options):
    return subprocess.run([str(part) for part in command], check=True, **options)


def output_of(command):
    return run(command, capture_output=True, text=True).stdout


def write_if_changed(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def prepare_sysroot():
    include = BUILD / "sysroot" / "include"
    cxx = BUILD / "sysroot" / "cxx"
    shutil.rmtree(BUILD / "sysroot", ignore_errors=True)
    shutil.copytree(SPIKE / "sysroot" / "include", include)
    cxx.mkdir(parents=True)
    site = (LIBCXX_HEADERS / "__config_site").read_text()
    for feature in ["THREADS", "MONOTONIC_CLOCK", "FILESYSTEM", "RANDOM_DEVICE", "LOCALIZATION", "WIDE_CHARACTERS",
                    "TIME_ZONE_DATABASE", "TERMINAL"]:
        site = site.replace(f"_LIBCPP_HAS_{feature} 1", f"_LIBCPP_HAS_{feature} 0")
    (cxx / "__config_site").write_text(site)
    return include, cxx


def freetype_option_header(variant):
    text = (SRC / "freetype/include/freetype/config/ftoption.h").read_text()
    if variant == "freetype-stock":
        return text
    settings = FREETYPE_VARIANTS[variant]
    undefine = [name for name in FREETYPE_TRIM_UNDEFINE if name not in settings["define"]]
    define = FREETYPE_TRIM_DEFINE + settings["define"]
    for name in undefine:
        text = re.sub(rf"^#define {name}\b.*$", f"/* trimmed: {name} */", text, flags=re.M)
    for name in define:
        text = re.sub(rf"^/\* #define {name} \*/$", f"#define {name}", text, flags=re.M)
        if f"#define {name}" not in text:
            text = text.replace("FT_BEGIN_HEADER\n", f"FT_BEGIN_HEADER\n#define {name}\n", 1)
    return text


def freetype_module_header(variant):
    modules = FREETYPE_VARIANTS[variant]["modules"]
    if modules is None:
        return (SRC / "freetype/include/freetype/config/ftmodule.h").read_text()
    return "".join(f"FT_USE_MODULE( {kind}, {name} )\n" for kind, name in modules)


def prepare_freetype_configs():
    for variant in FREETYPE_VARIANTS:
        config = BUILD / "freetype-config" / variant / "freetype" / "config"
        write_if_changed(config / "ftoption.h", freetype_option_header(variant))
        write_if_changed(config / "ftmodule.h", freetype_module_header(variant))


def library_table(include, cxx):
    stb = SRC / "stb"
    kb = SRC / "kb"
    sheenbidi = SRC / "sheenbidi"
    unibreak = SRC / "libunibreak/src"
    arena_hooks = [f"-I{DRIVERS}", "-include", "arena.h"]
    table = {
        "stb_truetype": {
            "language": "c", "sources": [stb / "stb_truetype.h"],
            "flags": arena_hooks + ["-DSTB_TRUETYPE_IMPLEMENTATION", "-DSTBTT_malloc(x,u)=((void)(u),jui_arena_allocate(x))",
                                    "-DSTBTT_free(x,u)=((void)(u),jui_arena_free(x))"],
            "headers": [f"-I{stb}"], "drivers": {"raster": ("raster_stb.c", [])}, "full_needs_arena": True,
        },
        "kb_text_shape": {
            "language": "c", "sources": [kb / "kb_text_shape.h"],
            "flags": ["-DKB_TEXT_SHAPE_IMPLEMENTATION", "-DKB_TEXT_SHAPE_NO_CRT"],
            "headers": [f"-I{kb}"],
            "drivers": {"shape": ("shape_kb.c", []), "break": ("break_kb.c", [])}, "full_needs_arena": False,
        },
        "sheenbidi": {
            "language": "c", "sources": [sheenbidi / "Source/SheenBidi.c"],
            "flags": ["-DSB_CONFIG_UNITY", f"-I{sheenbidi}/Source"], "headers": [f"-I{sheenbidi}/Headers"],
            "drivers": {"bidi": ("bidi_sheenbidi.c", [])}, "full_needs_arena": False,
        },
        "libunibreak": {
            "language": "c",
            "sources": [unibreak / name for name in UNIBREAK_SOURCES],
            "flags": [], "headers": [f"-I{unibreak}"],
            "drivers": {"break": ("break_unibreak.c", [])}, "full_needs_arena": False,
        },
    }
    for variant, settings in FREETYPE_VARIANTS.items():
        config = BUILD / "freetype-config" / variant
        headers = [f"-I{config}", f"-I{SRC}/freetype/include"]
        table[variant] = {
            "language": "c", "sources": [SRC / "freetype/src" / name for name in settings["sources"]],
            "flags": ["-DFT2_BUILD_LIBRARY", "-fvisibility=hidden"], "headers": headers,
            "drivers": {"raster": ("raster_freetype.c", [f"-DJUI_FREETYPE_LOAD_FLAGS={settings['load_flags']}"])},
            "full_needs_arena": False,
        }
    for variant, defines in HARFBUZZ_VARIANTS.items():
        table[variant] = {
            "language": "c++", "sources": [SRC / "harfbuzz/src/harfbuzz.cc"],
            "flags": defines + arena_hooks + [
                "-fvisibility=hidden", "-DHB_EXTERN=__attribute__((visibility(\"default\"))) extern",
                "-Dhb_malloc_impl=jui_arena_allocate", "-Dhb_calloc_impl=jui_arena_allocate_zeroed",
                "-Dhb_realloc_impl=jui_arena_reallocate", "-Dhb_free_impl=jui_arena_free"],
            "headers": [f"-I{SRC}/harfbuzz/src"], "drivers": {"shape": ("shape_harfbuzz.c", [])},
            "full_needs_arena": True,
        }
    return table


class Ninja:
    def __init__(self):
        self.lines = [
            "rule cc",
            "  command = $compiler $flags -MD -MF $out.d -c $in -o $out",
            "  depfile = $out.d",
            "  deps = gcc",
            "rule link",
            "  command = $compiler $flags $in -o $out",
        ]

    def compile(self, output, source, compiler, flags):
        self.lines.append(f"build {output}: cc {source}")
        self.lines.append(f"  compiler = {compiler}")
        self.lines.append("  flags = " + " ".join(ninja_quote(flag) for flag in flags))
        return output

    def link(self, output, inputs, compiler, flags):
        self.lines.append(f"build {output}: link " + " ".join(str(item) for item in inputs))
        self.lines.append(f"  compiler = {compiler}")
        self.lines.append("  flags = " + " ".join(ninja_quote(flag) for flag in flags))
        return output

    def write(self, path):
        write_if_changed(path, "\n".join(self.lines) + "\n")


def ninja_quote(flag):
    return shlex.quote(str(flag)).replace("$", "$$")


def size_compile_flags(target, language, include, cxx):
    flags = [f"--target={TARGETS[target]}"] + SIZE_FLAGS + ["-nostdlibinc"]
    flags.append("-fvisibility=default" if target == "wasm32" else "-fPIC")
    if language == "c++":
        flags += CXX_FLAGS + ["-nostdinc++", f"-isystem{cxx}", f"-isystem{LIBCXX_HEADERS}"]
    flags.append(f"-isystem{include}")
    return flags


def size_link_flags(target, exported, output):
    flags = [f"--target={TARGETS[target]}", "-Os", "-flto", "-nostdlib", "-fuse-ld=lld"]
    if target == "wasm32":
        flags += ["-Wl,--no-entry", "-Wl,--gc-sections", "-Wl,--allow-undefined", f"-Wl,-Map={output}.map"]
        flags += ["-Wl,--export=jui_text_run"] if exported else ["-Wl,--export-dynamic"]
    else:
        flags += ["-shared", "-Wl,--gc-sections", "-Wl,--build-id=none", "-Wl,--hash-style=gnu"]
        if exported:
            flags.append(f"-Wl,--version-script={BUILD / 'export.map'}")
    return flags


def artifact_suffix(target):
    return ".wasm" if target == "wasm32" else ".so"


def add_size_builds(ninja, table, include, cxx):
    artifacts = []
    write_if_changed(BUILD / "export.map", "{ global: jui_text_run; local: *; };\n")
    for target in TARGETS:
        support = []
        for name in ["arena", "sample", "atlas"]:
            output = BUILD / target / "support" / f"{name}.o"
            support.append(ninja.compile(output, DRIVERS / f"{name}.c", CLANG,
                                         size_compile_flags(target, "c", include, cxx) + [f"-I{DRIVERS}"]))
        baseline_object = ninja.compile(BUILD / target / "support" / "baseline.o", DRIVERS / "baseline.c", CLANG,
                                        size_compile_flags(target, "c", include, cxx) + [f"-I{DRIVERS}"])
        baseline = BUILD / target / f"baseline{artifact_suffix(target)}"
        ninja.link(baseline, [baseline_object] + support, CLANG, size_link_flags(target, True, baseline))
        artifacts.append({"library": "baseline", "kind": "driver", "driver": "baseline", "target": target,
                          "path": baseline})
        for library, spec in table.items():
            compiler = CLANGXX if spec["language"] == "c++" else CLANG
            objects = []
            for source in spec["sources"]:
                output = BUILD / target / library / (source.name.replace(".", "_") + ".o")
                flags = size_compile_flags(target, spec["language"], include, cxx) + spec["headers"] + spec["flags"]
                if source.suffix == ".h":
                    flags = flags + ["-x", spec["language"]]
                objects.append(ninja.compile(output, source, compiler, flags))
            full = BUILD / target / library / f"full{artifact_suffix(target)}"
            full_inputs = objects + ([support[0]] if spec["full_needs_arena"] else [])
            ninja.link(full, full_inputs, compiler, size_link_flags(target, False, full))
            artifacts.append({"library": library, "kind": "full", "driver": "", "target": target, "path": full})
            for driver, (driver_source, driver_flags) in spec["drivers"].items():
                driver_object = ninja.compile(
                    BUILD / target / library / f"driver_{driver}.o", DRIVERS / driver_source, CLANG,
                    size_compile_flags(target, "c", include, cxx) + [f"-I{DRIVERS}"] + spec["headers"] + driver_flags)
                linked = BUILD / target / library / f"driver_{driver}{artifact_suffix(target)}"
                ninja.link(linked, [driver_object] + objects + support, compiler, size_link_flags(target, True, linked))
                artifacts.append({"library": library, "kind": "driver", "driver": driver, "target": target,
                                  "path": linked})
    return artifacts


HOST_FLAGS = ["-Os", "-g0", "-fno-stack-protector", "-DNDEBUG", "-w", "-fno-omit-frame-pointer"]


def add_host_builds(ninja, table):
    host = BUILD / "host"
    support = [ninja.compile(host / "support" / f"{name}.o", DRIVERS / f"{name}.c", CLANG,
                             HOST_FLAGS + [f"-I{DRIVERS}"]) for name in ["arena", "sample", "atlas"]]
    measure_object = ninja.compile(host / "support" / "measure_ram.o", TOOLS / "measure_ram.c", CLANG,
                                   HOST_FLAGS + [f"-I{DRIVERS}"])
    library_objects = {}
    programs = {}
    for library, spec in table.items():
        compiler = CLANGXX if spec["language"] == "c++" else CLANG
        objects = []
        for source in spec["sources"]:
            flags = HOST_FLAGS + spec["headers"] + spec["flags"]
            if spec["language"] == "c++":
                flags = flags + CXX_FLAGS
            if source.suffix == ".h":
                flags = flags + ["-x", spec["language"]]
            objects.append(ninja.compile(host / library / (source.name.replace(".", "_") + ".o"), source, compiler,
                                         flags))
        library_objects[library] = objects
        for driver, (driver_source, driver_flags) in spec["drivers"].items():
            driver_object = ninja.compile(host / library / f"driver_{driver}.o", DRIVERS / driver_source, CLANG,
                                          HOST_FLAGS + [f"-I{DRIVERS}"] + spec["headers"] + driver_flags)
            program = host / library / f"measure_{driver}"
            ninja.link(program, [measure_object, driver_object] + objects + support, compiler, ["-fuse-ld=lld", "-lm"])
            programs[(library, driver)] = program
    quality_flags = HOST_FLAGS + [f"-I{DRIVERS}", f"-I{SRC}/stb"] + table["freetype-ui"]["headers"]
    quality_object = ninja.compile(host / "support" / "render_quality.o", TOOLS / "render_quality.c", CLANG,
                                   quality_flags)
    quality = host / "render_quality"
    ninja.link(quality, [quality_object] + library_objects["stb_truetype"] + library_objects["freetype-ui"] + support,
               CLANG, ["-fuse-ld=lld", "-lm"])
    return programs, quality


def elf_sections(path):
    sizes = {}
    for line in output_of([LLVM / "llvm-size", "-A", "-d", path]).splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[0].startswith("."):
            sizes[parts[0]] = int(parts[1])
    return {
        "code": sizes.get(".text", 0),
        "rodata": sum(size for name, size in sizes.items()
                      if name.startswith((".rodata", ".data.rel.ro", ".eh_frame", ".gcc_except_table"))),
        "data": sizes.get(".data", 0),
        "bss": sizes.get(".bss", 0) + sizes.get(".tbss", 0) + sizes.get(".tdata", 0),
    }


def wasm_sections(path):
    sizes = {"code": 0, "rodata": 0, "data": 0, "bss": 0}
    for line in output_of([LLVM / "llvm-objdump", "-h", path]).splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[1] == "CODE":
            sizes["code"] = int(parts[2], 16)
    for line in Path(str(path) + ".map").read_text().splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[3] in (".rodata", ".data", ".bss", ".tdata", ".tbss"):
            key = {".rodata": "rodata", ".data": "data", ".tdata": "data"}.get(parts[3], "bss")
            sizes[key] += int(parts[2], 16)
    return sizes


def undefined_symbols(path):
    names = []
    for line in output_of([LLVM / "llvm-nm", "-u", path]).splitlines():
        parts = line.split()
        if parts and parts[-1] not in ("__stack_pointer",):
            names.append(parts[-1])
    return sorted(set(names))


def measure_artifact(artifact):
    path = Path(artifact["path"])
    stripped = path.with_suffix(path.suffix + ".stripped")
    run([LLVM / "llvm-strip", "--strip-all", "-o", stripped, path])
    payload = stripped.read_bytes()
    sections = wasm_sections(path) if artifact["target"] == "wasm32" else elf_sections(path)
    result = dict(artifact)
    result["path"] = str(path.relative_to(BUILD))
    result.update(sections)
    result["stripped"] = len(payload)
    result["gzip"] = len(gzip.compress(payload, 9, mtime=0))
    result["brotli"] = len(brotli.compress(payload, quality=11))
    result["undefined"] = undefined_symbols(path)
    return result


def build_all():
    include, cxx = prepare_sysroot()
    prepare_freetype_configs()
    table = library_table(include, cxx)
    ninja = Ninja()
    artifacts = add_size_builds(ninja, table, include, cxx)
    programs, quality = add_host_builds(ninja, table)
    ninja.write(BUILD / "build.ninja")
    run(["ninja", "-C", BUILD, "-j", JOBS])
    return table, artifacts, programs, quality


def extract_inter():
    target = FONTS / "Inter-Regular.ttf"
    if not target.exists():
        with zipfile.ZipFile(FONTS / "Inter-4.1.zip") as archive:
            target.write_bytes(archive.read("extras/ttf/Inter-Regular.ttf"))
    return target


SUBSET_UNICODES = ",".join([
    "U+0020-007E", "U+00A0-017F", "U+0370-03FF", "U+0400-04FF", "U+2010-2027", "U+2030-203A", "U+20AC",
    "U+20B4", "U+20BD", "U+2116", "U+2122", "U+2190-2193", "U+2212", "U+FFFD",
])
SUBSET_PROFILES = {
    "full-layout": ["--layout-features=*", "--name-IDs=*"],
    "kern-only": ["--layout-features=kern", "--no-hinting", "--desubroutinize", "--name-IDs=1,2"],
    "no-layout": ["--layout-features=", "--no-hinting", "--desubroutinize", "--name-IDs=1,2",
                  "--drop-tables+=GDEF,GPOS,GSUB,kern,DSIG"],
}


def subset_fonts():
    fonts = {"Noto Sans 2.015 (hinted)": FONTS / "NotoSans-Regular-hinted.ttf",
             "Noto Sans 2.015 (unhinted)": FONTS / "NotoSans-Regular-unhinted.ttf",
             "Inter 4.1": extract_inter()}
    rows = []
    for font_name, path in fonts.items():
        original = path.read_bytes()
        rows.append(font_row(font_name, "original file", original, None))
        for profile, options in SUBSET_PROFILES.items():
            output = OUT / "fonts" / f"{path.stem}-{profile}.ttf"
            output.parent.mkdir(parents=True, exist_ok=True)
            run([sys.executable, "-I", "-m", "fontTools.subset", path, f"--unicodes={SUBSET_UNICODES}",
                 f"--output-file={output}", "--notdef-outline", "--recalc-bounds"] + options)
            woff2 = output.with_suffix(".woff2")
            run([sys.executable, "-I", "-m", "fontTools.subset", path, f"--unicodes={SUBSET_UNICODES}",
                 f"--output-file={woff2}", "--flavor=woff2", "--notdef-outline"] + options)
            rows.append(font_row(font_name, profile, output.read_bytes(), woff2.stat().st_size, output))
    return rows


def font_row(font_name, profile, payload, woff2_size, path=None):
    glyph_count = None
    if path is not None:
        glyph_count = int(output_of([sys.executable, "-I", "-c",
                                     "import sys; from fontTools.ttLib import TTFont; "
                                     "print(TTFont(sys.argv[1])['maxp'].numGlyphs)", path]).strip())
    return {"font": font_name, "profile": profile, "raw": len(payload),
            "gzip": len(gzip.compress(payload, 9, mtime=0)), "brotli": len(brotli.compress(payload, quality=11)),
            "woff2": woff2_size, "glyphs": glyph_count, "path": str(path) if path else ""}


RAM_FONTS = {
    "noto-hinted-full": "NotoSans-Regular-hinted.ttf",
    "noto-subset-kern": "NotoSans-Regular-unhinted-kern-only.ttf",
}


def ram_runs(programs):
    rows = []
    font_paths = {"noto-hinted-full": FONTS / RAM_FONTS["noto-hinted-full"],
                  "noto-subset-kern": OUT / "fonts" / RAM_FONTS["noto-subset-kern"]}
    for (library, driver), program in sorted(programs.items()):
        for font_key, font_path in font_paths.items():
            for pixel_height in (16, 32):
                if driver != "raster" and pixel_height == 32:
                    continue
                text = output_of([program, font_path, pixel_height]).strip()
                row = json.loads(text)
                row.update({"library": library, "driver": driver, "font": font_key, "pixel_height": pixel_height})
                rows.append(row)
    return rows


def pgm_to_png(source, target):
    payload = source.read_bytes()
    header, width, height, maximum, pixels = payload.split(maxsplit=4)
    width, height = int(width), int(height)
    rows = b"".join(b"\x01" + bytes((pixels[row * width + column] - (pixels[row * width + column - 1] if column else 0))
                                     & 0xFF for column in range(width)) for row in range(height))
    chunk = lambda kind, body: (struct.pack(">I", len(body)) + kind + body +
                                struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF))
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0)) +
           chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
    target.write_bytes(png)


QUALITY_MODES = ["stb_truetype", "FreeType unhinted", "FreeType bytecode v40", "FreeType light autohint"]
QUALITY_SIZES = [12, 14, 16]
QUALITY_LABEL_WIDTH = 250
QUALITY_GAP = 8


def read_pgm(path):
    header, width, height, maximum, pixels = path.read_bytes().split(maxsplit=4)
    return int(width), int(height), pixels


def quality_bands(path):
    width, height, pixels = read_pgm(path)
    bands = {}
    top = 0
    for mode in QUALITY_MODES:
        for size in QUALITY_SIZES:
            line_height = size + QUALITY_GAP
            bands[(mode, size)] = [255 - pixels[row * width + column] for row in range(top, top + line_height)
                                   for column in range(QUALITY_LABEL_WIDTH, width)]
            top += line_height
    return bands


def quality_metrics(path):
    bands = quality_bands(path)
    rows = []
    for mode in QUALITY_MODES:
        for size in QUALITY_SIZES:
            ink = bands[(mode, size)]
            covered = [value for value in ink if value > 25]
            rows.append({"mode": mode, "size": size,
                         "solid_share": round(sum(value > 204 for value in covered) / max(len(covered), 1), 3)})
    return rows


def render_quality(quality):
    images = SPIKE.parent.parent / "docs" / "spikes" / "text"
    images.mkdir(parents=True, exist_ok=True)
    rendered = []
    for name, font in [("noto-sans-hinted", FONTS / "NotoSans-Regular-hinted.ttf"),
                       ("inter", FONTS / "Inter-Regular.ttf")]:
        image = OUT / f"quality-{name}.pgm"
        zoom = OUT / f"quality-{name}-zoom.pgm"
        comparison = [json.loads(line) for line in output_of([quality, font, image, zoom]).splitlines()]
        entry = {"font": name, "metrics": quality_metrics(image), "glyph_comparison": comparison}
        for key, source in [("png", image), ("zoom", zoom)]:
            target = images / (source.stem + ".png")
            pgm_to_png(source, target)
            entry[key] = target.name
            entry[key + "_bytes"] = target.stat().st_size
        rendered.append(entry)
    return rendered


def toolchain_versions():
    clang = output_of([CLANG, "--version"]).splitlines()[0]
    fonttools = output_of([sys.executable, "-I", "-c", "import fontTools; print(fontTools.version)"]).strip()
    return {"clang": clang, "fonttools": fonttools, "brotli": getattr(brotli, "__version__", ""),
            "sources": json.loads((CACHE / "src" / "pins.json").read_text())}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    table, artifacts, programs, quality = build_all()
    sizes = [measure_artifact(artifact) for artifact in artifacts]
    fonts = subset_fonts()
    ram = ram_runs(programs)
    pictures = render_quality(quality)
    results = {"toolchain": toolchain_versions(), "sizes": sizes, "fonts": fonts, "ram": ram,
               "quality": pictures, "freetype_variants": {name: spec["about"] for name, spec in
                                                          FREETYPE_VARIANTS.items()}}
    (OUT / "results.json").write_text(json.dumps(results, indent=1, default=str))
    run([sys.executable, "-I", SPIKE / "report.py", OUT / "results.json", OUT / "tables.md"])
    print((OUT / "tables.md").read_text())


if __name__ == "__main__":
    main()
