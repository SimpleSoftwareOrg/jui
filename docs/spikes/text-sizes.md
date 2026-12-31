# Spike: compiled sizes of the text stack

*2026-12-18 · ticket #3 · milestone 0.0 Spikes · reproduce with [`spikes/text/run.sh`](../../spikes/text/run.sh)*

This spike replaces the text-stack estimates in [research-2026-12-18.md](../research-2026-12-18.md) and
[plan.md](../plan.md) §2 with measurements. Every number below comes from one script run from an empty cache.

## Answer

**0.1 should ship an stb-class rasteriser and no shaper. The numbers confirm the plan.**

| | wasm32 stripped | wasm32 gz | arm64 stripped | x86-64 stripped | heap peak | stack peak |
|---|---:|---:|---:|---:|---:|---:|
| stb_truetype: rasterise, GPOS pair kerning | 20.0 KiB | 9.2 KiB | 18.0 KiB | 21.1 KiB | 27.0 KiB | 4.4 KiB |
| FreeType, TrueType only, no hinting | 66.3 KiB | 28.4 KiB | 59.2 KiB | 62.8 KiB | 8.8–9.7 KiB | 17.8 KiB |
| FreeType + bytecode hinting | 92.9 KiB | 39.7 KiB | 81.5 KiB | 89.3 KiB | 14.2–35.9 KiB | 17.8 KiB |
| FreeType + light auto-hinting | 120.0 KiB | 52.1 KiB | 109.9 KiB | 124.7 KiB | 54.0–167.2 KiB | 33.1 KiB |
| Noto Sans, Latin + Cyrillic + Greek subset, `kern` only | 71.9 KiB raw | 35.0 KiB | 31.8 KiB br | 26.6 KiB woff2 | | |

- **stb_truetype costs 9 KiB gz on the web, a third of the smallest FreeType build.** It needs no libc
  imports on wasm32, and its heap works with a trivial stack arena: the high-water mark is 28.0 KiB against a
  27.0 KiB live peak. FreeType frees out of order: with the same arena, bytecode hinting reaches 729 KiB
  high-water for a 36 KiB live peak, so FreeType would need a real free-list allocator in its static pool.
- **The research's "trimmed FreeType under 30 KB" does not hold for a current FreeType.** The smallest useful
  build (TrueType driver, smooth rasteriser, no hinting, every optional feature off) is 59–66 KiB stripped.
  Under 30 KiB holds only for its gzip size on wasm (28.4 KiB). FreeType also imports `setjmp`/`longjmp` (the smooth
  rasteriser uses them), which freestanding wasm32 does not have.
- **Hinting is not worth its cost at 0.1.** It costs +27 KiB (bytecode) or +54 KiB (light autohint) over the
  unhinted FreeType, on top of FreeType's own +46 KiB over stb. At 12–16 px the difference is visible but
  small (see [Quality](#quality-stb_truetype-against-freetype)).
- **No shaper is needed for Latin, Cyrillic and Greek.** stb's GPOS pair kerning is already in the 20 KiB.
- **Line breaking was the surprise.** libunibreak, which covers UAX #14 plus graphemes for all of Unicode, is
  114 KiB stripped (20 KiB gz), and 108 KiB of that is Unicode property tables. kb_text_shape's segmentation-only
  path is 275 KiB (24 KiB gz). For 0.1, JUI should generate its own break-property table restricted to the
  shipped font's ~760 codepoints. That is an estimate of a few KiB and was not measured. libunibreak stays the
  fallback if exact UAX #14 matters more than 20 KiB gz.
- **The subset font fits J5 as a transfer size, not as a disk size.** A Latin + Cyrillic + Greek subset
  (Basic Latin through Latin Extended-A, Greek, the whole Cyrillic block, punctuation, €/₴/₽/№/™) is
  760–772 glyphs. On disk that is 45–72 KiB raw, and on the wire 21–36 KiB as gzip, brotli or woff2. Noto Sans
  and Inter are within 5 KiB of each other.
- **wasm budget for 0.1 text:** about 9 KiB gz of code, plus the font, plus the breaker. The font is 32 KiB br if
  it ships inside the module, or nothing if it is fetched separately. That leaves most of the 150 KiB gz for the
  rest of JUI.

**Complex scripts (build option, after 1.0): the range was +150–500 KiB. The measured range is +380–490 KiB
raw and +80–155 KiB gz.**

| complex-script stack | wasm32 stripped | wasm32 gz | wasm32 br | arm64 stripped | arm64 gz | heap peak (Latin/Cyrillic/Greek sample) |
|---|---:|---:|---:|---:|---:|---:|
| kb_text_shape (shaping + its own bidi, script and line segmentation) | 483.6 KiB | 78.3 KiB | 66.6 KiB | 480.5 KiB | 91.9 KiB | 119 KiB (subset font) to 480 KiB (full Noto Sans) |
| HarfBuzz `HB_TINY` + SheenBidi + libunibreak | 405.7 KiB | 125.9 KiB | 102.2 KiB | 383.7 KiB | 152.9 KiB | 9.8–12.0 KiB + 6.3 KiB, plus 24 KiB SheenBidi bss |
| HarfBuzz `HB_LEAN` alone, for comparison | 469.1 KiB | 161.5 KiB | 128.9 KiB | 421.9 KiB | 208.9 KiB | 16.6–26.8 KiB |

Recommendation for the option: **kb_text_shape first, gated on a RAM test with real Arabic and Devanagari
fonts.** It is C, a single zlib-licensed header, has no libc imports on wasm32, and replaces three libraries, because its
segmentation brings bidi, script runs and line breaks. It is also the smallest compressed: 78 KiB gz against
126 KiB. Its cost is heap. It unpacks each font into a 189 KiB blob (full Noto Sans; 30 KiB for the subset), and
shaping the three-script sample added 80 KiB (subset) to 258 KiB (full font) of state. With the full font the
peak was 480 KiB, half of the 1 MiB budget, so the option needs subset fonts or the fixed-memory context (`kbts_PlaceShapeContextFixedMemory`) with
a hard cap. HarfBuzz `HB_TINY` with SheenBidi is the fallback when RAM matters more than a C-only build. It
uses a tenth of the heap but is C++ (built here with `-fno-exceptions -fno-rtti` against libc++ headers, with
no C++ runtime imported) and 60% larger compressed. Either way the option cannot fit the 0.1 web budget of
150 KiB gz next to the rest of JUI, so on the web it should be a separately loaded module.

## Method

- **Machine and tools:** x86-64 Linux workstation, Ubuntu clang 22.1.2 (also used as `ld.lld`/`wasm-ld`),
  llvm-strip/llvm-size/llvm-nm 22, Python 3.12 with fontTools 4.69.1 and brotli 1.2.1 in a venv.
  There is no NDK, Emscripten, wasi-sdk or binaryen.
- **Targets:** `wasm32-unknown-unknown`, `aarch64-linux-android29`, `x86_64-linux-gnu`.
- **Freestanding on every target.** No libc headers are used: a small set of declaration-only headers lives in
  [`spikes/text/sysroot/include`](../../spikes/text/sysroot/include), plus clang's own headers. HarfBuzz also
  uses the installed libc++ 22 headers with threads, locale, wide characters and filesystem turned off.
  Every libc function stays undefined: an import on wasm32, an undefined dynamic symbol on ELF. The tables
  list them. **Android and x86-64 are therefore measured as shared objects linked with `-nostdlib`, not as
  NDK builds.** No bionic headers, no crt objects and no APK packaging are included.
- **Compile:** `-Os -flto -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables
  -fno-stack-protector -DNDEBUG`, `-fPIC` on ELF. C++ adds `-std=c++17 -fno-exceptions -fno-rtti
  -fno-threadsafe-statics`.
- **Link:** full LTO, `--gc-sections`. Two links per library and target:
  - **driver build** exports only `jui_text_run` (a version script on ELF, `--export` on wasm), so LTO and
    `--gc-sections` keep only what a tiny driver reaches. This is the realistic number.
  - **full build** exports the whole public API (`-shared` on ELF, `--export-dynamic` on wasm). It is the
    upper bound.
- **Drivers** ([`spikes/text/drivers`](../../spikes/text/drivers)) handle one Latin + Cyrillic + Greek string
  (143 codepoints, 89 distinct characters of which 88 have ink: Bulgarian and Greek pangrams plus "AVATAR Ty."
  for kerning):
  - **raster** (stb, FreeType): rasterises every distinct glyph into a 256×256 R8 atlas with a shelf packer
    and sums kerned advances.
  - **shape** (kb, HarfBuzz): shapes the string.
  - **bidi** (SheenBidi): builds the paragraph and line runs.
  - **break** (libunibreak, kb): computes line and grapheme breaks.

  The font is passed in at run time, so no font bytes are in any binary. A `baseline` driver measures the
  scaffolding itself: 1.0 KiB wasm, 2.5–2.7 KiB ELF.
- **Sizes:**
  - **code** is `.text`, or the wasm `CODE` section.
  - **rodata** is `.rodata` + `.data.rel.ro`, or the wasm `.rodata` segment.
  - **data** and **bss** come from the ELF sections and the wasm linker map.
  - **stripped** is the file after `llvm-strip --strip-all`.
  - **gz** is gzip level 9 and **br** is brotli quality 11, both of the stripped file.
  - The ELF stripped size also includes dynamic-linking tables, which a static link into JUI would not have.
- **RAM:** each driver is also built for the host (x86-64, `-Os`, glibc only for file I/O in the harness) and
  run by [`tools/measure_ram.c`](../../spikes/text/tools/measure_ram.c):
  - **Heap:** every library allocation goes through [`drivers/arena.c`](../../spikes/text/drivers/arena.c)
    (stb `STBTT_malloc`, FreeType `FT_Memory`, kb's allocator callback, HarfBuzz `hb_malloc_impl`, SheenBidi
    `SBAllocatorCreate`).
  - **Peak live** is the most bytes outstanding at once, which is what an ideal allocator needs.
  - **High-water** is the peak of a stack arena that only reclaims from the top, which is what the simplest
    static allocator needs.
  - **Stack** is measured by painting 512 KiB below the caller and counting overwritten bytes (±64 B).
  - **Atlas:** the 64 KiB atlas is the caller's and is not included.
  - **Pointers:** host pointers are 64-bit, so wasm32 needs somewhat less.
- **Fonts:**
  - **Measured:** Noto Sans 2.015 Regular (hinted and unhinted TTF) and Inter 4.1 Regular (static TTF).
  - **Subset:** subset with fontTools `pyftsubset`, codepoints `U+0020-007E, U+00A0-017F, U+0370-03FF,
    U+0400-04FF, U+2010-2027, U+2030-203A, U+20AC, U+20B4, U+20BD, U+2116, U+2122, U+2190-2193, U+2212,
    U+FFFD`.
  - **Profiles:** `full-layout` keeps all features and hinting. `kern-only` keeps GPOS `kern`, drops hinting and
    trims `name`. `no-layout` drops GDEF/GPOS/GSUB/kern as well.
  - **RAM fonts:** RAM is measured with the full hinted Noto Sans file and with the unhinted `kern-only`
    subset.

### FreeType configurations

FreeType was configured the way `docs/INSTALL.ANY` and `docs/CUSTOMIZE` describe: the unity sources of the
chosen modules, plus a private `ftoption.h` and `ftmodule.h` placed ahead of FreeType's own on the include path.
[`spike.py`](../../spikes/text/spike.py) generates both files from upstream's.

**Turned off in every trimmed variant:**
- Environment properties, LZW, zlib, PostScript names, the Adobe glyph list, Mac fonts, resource-fork guessing
  and incremental loading.
- SVG, embedded bitmaps, colour layers, SFNT names, and every cmap format except 4 and 12.
- GX variations, VARC, BDF, and the CJK and Indic auto-hinter scripts.
- File streams (`FT_CONFIG_OPTION_DISABLE_STREAM_SUPPORT`; fonts are opened from memory).

**Turned on:** `TT_CONFIG_OPTION_GPOS_KERNING`, so that FreeType kerns like stb does.

| variant | modules | load flags in the driver |
|---|---|---|
| freetype-tt | sfnt, truetype, smooth | `FT_LOAD_NO_HINTING` |
| freetype-tt-bytecode | + bytecode interpreter (v40, subpixel-hinting option on) | `FT_LOAD_TARGET_NORMAL` |
| freetype-tt-autofit | + autofit, no bytecode | `FT_LOAD_TARGET_LIGHT` |
| freetype-tt-cff | + cff, psaux, pshinter, psnames | `FT_LOAD_NO_HINTING` |
| freetype-ui | TrueType + CFF + bytecode + autofit | `FT_LOAD_TARGET_NORMAL` |
| freetype-stock | upstream default `modules.cfg` modules and default `ftoption.h` (bundled zlib) | `FT_LOAD_TARGET_NORMAL` |

**HarfBuzz** is built from the amalgamated `harfbuzz.cc` in three ways: `-DHB_TINY`; `-DHB_LEAN -DHB_NO_MT`;
and stock with `-DHB_NO_MT`, because a freestanding target has no threads. Its public API is marked with
default visibility and everything else is hidden, as upstream's own build does.
**SheenBidi** is built as a unity build (`SB_CONFIG_UNITY`). **libunibreak** uses the sources from its
`Makefile.am`. **kb_text_shape** uses `KB_TEXT_SHAPE_NO_CRT`.

### Pinned sources

| component | source | pin |
|---|---|---|
| stb_truetype v1.28 | github.com/nothings/stb | commit `21866938dc8288aec83f31bb02e655a0d3847cd7` |
| FreeType 2.15.0 | gitlab.freedesktop.org/freetype/freetype | tag `VER-2-15-0` = `37515cf56ba3349656049edbed89ffc6f6466f2d` |
| kb_text_shape v2.34a | github.com/JimmyLefevre/kb | commit `bb4b226e3343f13e3043f3291193f180d54c5c76` |
| HarfBuzz 15.2.0 | github.com/harfbuzz/harfbuzz | tag `15.2.0` = `ed51d202cfd0c29372d3ee056eb0dc715688a410` |
| SheenBidi 3.1.0 | github.com/Tehreer/SheenBidi | tag `v3.1.0` = `ad1e91b4fc0f70480bd817931c05699837b1b7fb` |
| libunibreak 8.0.1 | github.com/adah1972/libunibreak | tag `libunibreak_8_0_1` = `ff24f284a567a006c183b3507b6c650d6ec68b94` |
| Noto Sans 2.015 Regular | notofonts.github.io `fonts/NotoSans/{hinted,unhinted}/ttf` at `3a2262c1710440df154ef613c8d7a206c51035d8` | sha256 `478c558e…` (hinted), `f3961a9c…` (unhinted) |
| Inter 4.1 | github.com/rsms/inter release `v4.1`, `Inter-4.1.zip` → `extras/ttf/Inter-Regular.ttf` | zip sha256 `9883fdd4…` |

[`run.sh`](../../spikes/text/run.sh) checks every commit and hash, and fails if one has moved. The script
treats downloaded code as data: it runs no upstream configure script, build system or test.

## Results

### Sizes: driver builds (only what the driver reaches), KiB

| library | use | wasm32 stripped | wasm32 gz | arm64 stripped | arm64 gz | x86-64 stripped | x86-64 gz |
|---|---|---:|---:|---:|---:|---:|---:|
| baseline | driver scaffolding only | 1.0 | 0.8 | 2.7 | 1.2 | 2.5 | 1.2 |
| stb_truetype | rasterise into atlas | 20.0 | 9.2 | 18.0 | 12.0 | 21.1 | 12.8 |
| freetype-tt | rasterise, no hinting | 66.3 | 28.4 | 59.2 | 36.2 | 62.8 | 36.5 |
| freetype-tt-bytecode | rasterise, bytecode hinting | 92.9 | 39.7 | 81.5 | 49.9 | 89.3 | 51.4 |
| freetype-tt-autofit | rasterise, light auto-hinting | 120.0 | 52.1 | 109.9 | 64.1 | 124.7 | 66.6 |
| freetype-tt-cff | rasterise, CFF driver linked | 157.1 | 66.0 | 146.4 | 86.9 | 159.8 | 88.7 |
| freetype-ui | bytecode + autofit + CFF | 237.4 | 101.3 | 219.2 | 128.6 | 246.2 | 132.4 |
| freetype-stock | default build | 549.0 | 234.1 | 499.7 | 288.4 | 558.9 | 298.4 |
| libunibreak | line + grapheme breaks | 114.2 | 19.7 | 115.4 | 20.9 | 115.4 | 21.1 |
| kb_text_shape | line + grapheme breaks only | 275.1 | 23.8 | 276.8 | 25.5 | 276.9 | 25.5 |
| kb_text_shape | shape | 483.6 | 78.3 | 480.5 | 91.9 | 486.5 | 93.0 |
| sheenbidi | paragraph + line runs | 30.4 | 8.8 | 30.5 | 10.7 | 31.6 | 10.8 |
| harfbuzz-tiny | shape | 261.1 | 97.4 | 237.8 | 121.3 | 238.2 | 121.8 |
| harfbuzz-lean | shape | 469.1 | 161.5 | 421.9 | 208.9 | 426.4 | 210.6 |
| harfbuzz-stock | shape | 709.0 | 239.2 | 618.9 | 309.3 | 638.3 | 316.1 |

Where the bytes go (wasm32 driver builds, code / rodata in KiB):
- **stb** 19.3 / 0.3.
- **FreeType tt** 63.6 / 2.1; autofit adds 24 KiB of rodata (its script tables).
- **libunibreak** 6.2 / 107.7.
- **kb break** 10.6 / 264.2, **kb shape** 92.5 / 387.0.
- **SheenBidi** 12.4 / 17.6, plus a 24 KiB static scratch pool in bss (`SB_CONFIG_SCRATCH_*`, can be turned off).
- **HarfBuzz tiny** 185.2 / 74.0.

The table-heavy libraries compress 5–12×. Code compresses about 2×.

### Sizes: full builds (whole public API exported), KiB

| library | wasm32 stripped | wasm32 gz | arm64 stripped | arm64 gz | x86-64 stripped | x86-64 gz |
|---|---:|---:|---:|---:|---:|---:|
| stb_truetype | 36.5 | 16.0 | 38.4 | 22.7 | 42.9 | 24.7 |
| freetype-tt | 80.7 | 34.1 | 77.3 | 44.6 | 80.5 | 45.2 |
| freetype-tt-bytecode | 107.5 | 45.3 | 100.0 | 58.3 | 107.1 | 59.9 |
| freetype-tt-autofit | 132.8 | 56.9 | 126.5 | 71.3 | 140.4 | 73.8 |
| freetype-tt-cff | 171.5 | 71.6 | 164.5 | 95.2 | 177.3 | 97.2 |
| freetype-ui | 250.2 | 105.9 | 236.0 | 135.5 | 262.0 | 139.5 |
| freetype-stock | 601.2 | 254.1 | 557.8 | 316.8 | 617.4 | 327.4 |
| libunibreak | 132.6 | 25.7 | 134.0 | 27.6 | 133.8 | 27.9 |
| kb_text_shape | 505.1 | 87.8 | 507.0 | 104.5 | 509.4 | 105.6 |
| sheenbidi | 79.6 | 20.2 | 81.1 | 23.4 | 81.7 | 23.4 |
| harfbuzz-tiny | 379.2 | 137.1 | 355.5 | 177.7 | 348.8 | 176.9 |
| harfbuzz-lean | 602.3 | 203.3 | 552.8 | 269.9 | 551.2 | 270.5 |
| harfbuzz-stock | 948.0 | 312.9 | 852.6 | 415.6 | 866.6 | 424.3 |

### libc each driver build still needs (wasm32 imports)

| library | imports |
|---|---|
| stb_truetype | none (`floor`/`ceil` and `memcpy`/`memset` become wasm instructions) |
| freetype-tt, -bytecode, -autofit | `setjmp`, `longjmp`, `qsort`, `strcmp`, `strstr`, `wcslen` |
| freetype-tt-cff, freetype-ui | the above + `memcmp`, `strlen`, `strncmp` |
| libunibreak | `strncmp` |
| kb_text_shape (break, shape) | none |
| sheenbidi | `malloc`, `realloc`, `free` (its allocator object is allocated before a custom allocator can be installed) |
| harfbuzz-tiny | `strchr`, `strcmp`, `strlen`, `strncmp`, `strstr` (no C++ runtime) |

### RAM: rasterising the sample into a 256×256 R8 atlas (x86-64 host build, bytes)

All 88 distinct glyphs fit the atlas at 32 px. The atlas itself (65,536 B) is extra.

| rasteriser | font | px | heap peak live | stack arena high-water | allocations | live after face setup | stack peak |
|---|---|---:|---:|---:|---:|---:|---:|
| stb_truetype | Noto subset | 16 | 27,628 | 28,720 | 454 | 0 | 4,552 |
| stb_truetype | Noto subset | 32 | 27,908 | 29,024 | 454 | 0 | 4,552 |
| stb_truetype | Noto full hinted | 16 | 27,628 | 28,720 | 454 | 0 | 4,520 |
| freetype-tt | Noto subset | 16 | 9,062 | 11,824 | 134 | 3,990 | 18,224 |
| freetype-tt | Noto subset | 32 | 9,062 | 12,352 | 134 | 3,990 | 18,224 |
| freetype-tt | Noto full hinted | 16 | 9,934 | 12,784 | 138 | 4,862 | 18,224 |
| freetype-tt-bytecode | Noto subset (no instructions) | 16 | 14,546 | 17,408 | 145 | 4,190 | 18,224 |
| freetype-tt-bytecode | Noto full hinted | 16 | 36,797 | 745,968 | 797 | 5,662 | 18,224 |
| freetype-tt-bytecode | Noto full hinted | 32 | 36,797 | 745,968 | 797 | 5,662 | 18,224 |
| freetype-tt-autofit | Noto subset | 16 | 55,334 | 90,144 | 1,031 | 4,062 | 33,928 |
| freetype-tt-autofit | Noto full hinted | 16 | 171,238 | 296,544 | 2,925 | 4,934 | 33,928 |

**stb.** Almost all of stb's peak is one 25 KiB block (25,608 B): the rasteriser's 800-entry active-edge chunk, allocated
again for every glyph. It does not depend on pixel size, and a fixed scratch buffer or a smaller chunk count in a
local patch would remove most of it.

**FreeType.** It keeps about 4–6 KiB per open face and size. The smooth rasteriser's 16 KiB cell pool is on the
stack, and the auto-hinter doubles the stack. The auto-hinter also sizes its per-glyph style table by the
whole font, so the 3,884-glyph full Noto Sans needs 167 KiB, against 54 KiB for the 760-glyph subset.

### RAM: shaping, bidi and breaking the sample (x86-64 host build, bytes)

| library | font | heap peak live | live after font setup | live at end | stack peak |
|---|---|---:|---:|---:|---:|
| kb_text_shape shape | Noto subset | 121,748 | 39,663 | 0 | 11,024 |
| kb_text_shape shape | Noto full hinted | 491,101 | 226,782 | 0 | 11,024 |
| kb_text_shape break | – | 0 | 0 | 0 | 4,488 |
| harfbuzz-tiny | Noto subset | 10,082 | 1,264 | 378 | 4,376 |
| harfbuzz-tiny | Noto full hinted | 12,266 | 1,264 | 378 | 4,328 |
| harfbuzz-lean | Noto full hinted | 27,466 | 1,344 | 378 | 4,488 |
| sheenbidi | – | 6,449 | 0 | 0 | 3,560 |
| libunibreak | – | 0 | 0 | 0 | 4,616 |

HarfBuzz's 378 B left at the end are lazily created static objects, not a leak.

### Fonts (KiB)

| font | subset profile | glyphs | raw | gz | br | woff2 |
|---|---|---:|---:|---:|---:|---:|
| Noto Sans 2.015 hinted | original file | – | 607.0 | 305.7 | 238.4 | – |
| Noto Sans 2.015 hinted | full-layout | 1114 | 154.6 | 75.2 | 64.7 | 56.7 |
| Noto Sans 2.015 unhinted | full-layout | 1114 | 112.1 | 53.1 | 46.4 | 39.8 |
| Noto Sans 2.015 | kern-only | 760 | 71.9 | 35.0 | 31.8 | 26.6 |
| Noto Sans 2.015 | no-layout | 760 | 50.0 | 31.1 | 28.8 | 23.6 |
| Inter 4.1 | original file | – | 402.0 | 192.4 | 153.8 | – |
| Inter 4.1 | full-layout | 1312 | 163.5 | 76.9 | 65.1 | 57.4 |
| Inter 4.1 | kern-only | 772 | 70.9 | 36.3 | 32.4 | 27.5 |
| Inter 4.1 | no-layout | 772 | 45.4 | 28.1 | 25.9 | 21.1 |

`full-layout` also pulls in glyphs reachable through GSUB (small caps, alternates, fractions), hence 1,114
glyphs against 760.

## Quality: stb_truetype against FreeType

The sample "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω" is set at 12, 14 and 16 px (em size, the same
scale for both libraries), with kerning, integer glyph origins and linear coverage. The four rasterisers, top to
bottom, are stb_truetype, FreeType unhinted, FreeType bytecode v40 and FreeType light autohint.

Noto Sans (hinted TTF):

![Noto Sans at 12, 14, 16 px](text/quality-noto-sans-hinted.png)

Zoom ×4 of the 12 px lines, in the same order:

![Noto Sans 12 px zoomed](text/quality-noto-sans-hinted-zoom.png)

Inter 4.1: [full](text/quality-inter.png), [zoom](text/quality-inter-zoom.png).

| measure | 12 px | 14 px | 16 px |
|---|---:|---:|---:|
| stb vs FreeType unhinted, mean abs difference per inked pixel, same glyph and origin (0–255), Noto / Inter | 6.1 / 4.8 | 7.2 / 5.2 | 7.3 / 5.9 |
| share of inked pixels above 80% coverage, Noto: stb / FT unhinted / FT bytecode / FT light | .29 / .28 / .39 / .38 | .32 / .32 / .40 / .40 | .33 / .33 / .39 / .39 |

**Judgement.** stb_truetype and unhinted FreeType draw the same glyphs. Compared glyph by glyph at the same
origin, the coverage differs by 5–7 of 255 on average, with isolated edge pixels up to 90, and the eye cannot
tell the lines apart. Hinting is a visible change. Bytecode v40 and the light auto-hinter both snap the
baseline, x-height and cap height to whole pixels. That raises the share of near-solid pixels from about 0.30 to
about 0.39, so horizontals and round tops look darker and sharper. The effect is clearest in the Cyrillic
and Greek lowercase at 12 px, and the two hinting modes are almost indistinguishable from each other. On a
1× Linux screen hinted 12–14 px text is better, but unhinted text is readable and even. On HiDPI screens and
on phones the difference disappears. Hinting does not justify 73–100 KiB more code than stb and FreeType's
allocator needs at 0.1. If 1× back-office screens prove too soft, the first thing to try is choosing the pixel scale so
the font's x-height lands on a whole pixel. That costs a few lines and gets part of the light-hinting effect;
it was not measured here.

## What was not measured, and why

- **No device builds.** There is no Android NDK or bionic, so arm64 is a `-nostdlib` shared object with libc left
  undefined. That leaves out APK, crt and dynamic-linker overhead and Android's 16 KiB page alignment (lld does
  not pad the file). There is no wasi-libc or Emscripten, so wasm32 is freestanding with libc as imports, and
  binaryen `wasm-opt` was not run. It usually removes another 5–15%. (Since #2056 the build runs it over the web modules: 3.2 % of the core after gzip.)
- **RAM was measured only on the x86-64 host**, with 64-bit pointers, not on wasm32 or a phone. No code ran in a
  browser or on Android.
- **FreeType on freestanding wasm32 needs `setjmp`/`longjmp`.** The sizes are real, but running the build would
  need wasm exception-handling based setjmp support or a patch to the smooth rasteriser. Neither was tried.
- **Complex scripts were measured for size only.** Heap and correctness were measured on the Latin, Cyrillic
  and Greek sample, not with Arabic, Hebrew or Indic fonts and text. kb_text_shape's heap grows per script, so
  its complex-script RAM is still open.
- **A JUI-owned break table** restricted to the font's codepoints is an estimate (a few KiB), not a measurement.
- **Other items:**
  - GameTextInput and accesskit-c, which the research also lists as unmeasured, are not text-stack libraries
    and are outside #3.
  - No ICF (`--icf=all`) was used; it would shrink the C++ HarfBuzz builds more than the C libraries.
  - Brotli sizes come from the Python `brotli` module at quality 11, because no brotli CLI is installed.
  - Stack figures are ±64 B and vary by a few dozen bytes between runs.

## Reproduce

The study code was removed from the tree; it stays in the history at commit `b8595ef9e`.

```sh
JUI_TEXT_CACHE=/some/empty/dir spikes/text/run.sh
```

The script:
1. Fetches the pinned sources and fonts, and builds the venv.
2. Generates the FreeType configs and the freestanding sysroot, and builds everything through one Ninja file
   (8 jobs).
3. Measures every artifact, subsets the fonts, runs the RAM harness and renders the PNGs into
   `docs/spikes/text/`.
4. Writes `out/results.json` and `out/tables.md` in the cache. `out/tables.md` holds every artifact's sections,
   the full RAM table and the libc imports.

Sizes are byte-identical between runs. Stack figures may move by a few bytes.
