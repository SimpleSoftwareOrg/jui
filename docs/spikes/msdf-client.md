# Spike: MSDF built on the client from font outlines

*2026-12-18 · #99 · follows the LUI reuse spike ([lui-reuse.md](lui-reuse.md), #97) and #3 ([text-sizes.md](text-sizes.md)) ·
reproduce with [`spikes/msdf/run.sh`](../../spikes/msdf/run.sh)*

This is option A for MSDF text. The app ships only the font, a plain TTF. The client builds each glyph's
multi-channel signed distance field the first time the glyph is used. Nothing is precomputed. Advances, bounds and
kerning come from the font, and the atlas holds only the glyphs in use. The spike writes the generator in C under
JUI's rules (static memory, no allocation, no libm) on top of stb_truetype outlines. It then measures that generator
against LUI's offline `lui-fontc` (Rust, fdsm 0.8.0), which the LUI spike rebuilt.

## Answer

**Option A is cheap to ship and matches LUI's generator exactly. It costs CPU time at first use, not bytes.**

- **Exact match.** For all 736 inked glyphs of the 738-codepoint Noto subset, the C generator writes the same
  32/4 tiles as LUI's `lui-fontc`, byte for byte (420,737 of 420,737 texels). Placement uses the fixed plane bounds.
  Rendered text is therefore identical to LUI's fixed atlas at every size measured.
- **Deterministic.** Four builds produce the same bytes for every glyph of both fonts: x86-64 at `-Os` and `-O2`,
  and wasm32 at `-Os` and `-O2` run in node. An x86-64 build with FMA contraction differs in 178 of 738 glyphs, so
  `-ffp-contract=off` is required.
- **Bytes.** The whole text path for Bulgarian + ASCII is 24.7 KiB brotli on the web: font, parser, generator and
  shader. For the full 738-glyph subset it is 45.8 KiB. The two reference points are 374 KiB for LUI's offline
  atlas and 41 KiB for stb coverage. The generator and its glue add about 8 KiB brotli to the stb parser that the
  coverage path ships anyway.
- **Time.** A glyph takes 0.23–0.31 ms natively and 0.29–0.43 ms in wasm. A first screen of 80 distinct glyphs
  costs 21–22 ms natively and 27–33 ms in wasm (cold instance, first pass). That is about 100 times stb's coverage
  rasteriser (1.7–3.7 µs per glyph).
- **What it does not fix.** MSDF at 12–16 px is still as soft as LUI's atlas was: a mean |Δ| of 13.5–14.8 against
  stb, and a solid-pixel share of 0.175 against 0.230 at 12 px. From 24 device px up it is within 4.9–8.7.

So option A removes MSDF's size problem but not its small-size softness. If JUI ships MSDF, the way to do it is
this generator for text of 24 device px and up and for zoom (option (c) of the LUI spike), with stb coverage
below that.

## Method

- **Fonts.** Both fonts are cut from Noto Sans 2.015 unhinted (the #3 pin, by SHA-256) with `pyftsubset`. The cut
  keeps the `kern` feature in GPOS, drops hinting, desubroutinizes and keeps name IDs 1 and 2. The output is a plain
  TTF; the client has no woff2 decoder.
  - `noto-subset.ttf`: the #3 and LUI codepoint list, 738 codepoints, 760 glyphs.
  - `noto-bg.ttf`: ASCII 0x20–0x7E, U+0410–U+044F, Ё ё Ѝ ѝ, – — ‘ ’ “ ” „ … € № NBSP « » ° ©. That is 178
    codepoints and 184 glyphs.
- **Kerning.** stb_truetype reads GPOS pair kerning: lookup types 2 and 9, formats 1 and 2. A fontTools reference
  flattens each lookup with OpenType semantics (the first subtable that covers the pair wins, lookups add up). It
  agrees with stb on every pair: 16,060 nonzero pairs in the subset and 1,578 in the Bulgarian font, with 0
  mismatches. GPOS stays as it is (6.0 KiB in the Bulgarian font). A flat pair list would be larger.
- **The generator** follows msdfgen (Viktor Chlumský, MIT) and fdsm 0.8.0 (MIT, the Rust port LUI uses), as
  fdsm's `edge_coloring_simple` + `generate_msdf` + `correct_error_msdf` + `correct_sign_msdf` pipeline. The
  algorithms were read from their sources; no code was copied.
  - Edge colouring: corner threshold sin α = 0.03, fdsm's seed and colour switching, teardrop splitting, and the
    contour rotated to start at a corner.
  - Distance: per-channel true distance with the orthogonality tie-break, output as pseudo-distance. Edges are
    grouped by colour class. A bounding-box test skips edges that cannot be nearer, and it leaves the result
    unchanged.
  - Error correction: edge-priority mode with the distance check at edges. Corners and edges are protected, then
    clashes are found, the distance check runs, and the median is applied.
  - Sign correction: scanline fill with the non-zero rule.
  - All arithmetic is `double`, with `-ffp-contract=off`. Freestanding wasm has no libm, so `acos`, `cos` and `sin`
    are our own Taylor series with half-angle reduction, and `cbrt` is a bit-level guess plus three Halley steps.
    Against glibc over their input ranges, the largest errors are 4.4e-16 for acos, 1.1e-16 for sin and cos, and
    8.1e-16 relative for cbrt. That was a development check, not part of `run.sh`.
    Only `sqrt` and `fabs` come from the compiler, and both are single exact IEEE instructions.
- **Tile placement** is LUI's with the placement fix:
  - scale = 32 / units per em;
  - tile = ceil(bbox × scale + range), where bbox covers the outline points and control points;
  - margin = range / 2;
  - plane right and top = left and bottom + tile / 32.
- **stb outlines and implied points.** stb_truetype gives integer vertices, and it rounds the implied on-curve
  midpoint between two off-curve points down (`>> 1`). fdsm, via ttf-parser, uses the exact half. The 0.5-unit
  shift is enough to change corner detection and edge colouring (glyph J, for example). In development builds this
  changed channel assignment in many glyphs (79.5% identical texels, median channel off by up to 17).
  - [`msdf_outline.c`](../../spikes/msdf/msdf_outline.c) reads the glyph's `glyf` flags to tell real on-curve
    points from implied ones. It handles simple glyphs and composites made of offsets. Every implied midpoint gets
    its exact value back.
  - This took the last 356 differing texels in 162 glyphs to zero. It costs about 1 KiB brotli.
- **Static memory.** One `struct msdf_glyph_job` holds everything:
  - the shape (160 segments);
  - the tile (2,304 texels: float RGB field, sign and stencil, per-row crossings);
  - the raw outline;
  - an 8 KiB bump arena that serves stb's `STBTT_malloc`, where free is a no-op and the arena resets per glyph.
- **Builds.** clang 22.1.2 with `-Os -flto -ffunction-sections -fdata-sections -ffp-contract=off -fno-math-errno
  -nostdlibinc`, linked with lld and `--gc-sections`. Targets are wasm32 (freestanding), `aarch64-linux-android29`
  and x86-64 Linux.
  - Sizes are measured as #3 measured them: a driver that calls the part, minus an empty driver, then `llvm-strip`,
    gzip -9 and brotli 11.
  - The **parser** driver uses stb's `InitFont`, `FindGlyphIndex`, `GetGlyphHMetrics`, `GetFontVMetrics`,
    `GetGlyphKernAdvance` and `GetGlyphShape`.
  - The **generator** driver feeds a vertex list into `msdf_shape_*` and `msdf_generate`.
  - **Total** is the real glue: font → glyph → tile, including `msdf_outline.c`.
  - arm64 was built for size only. No emulator was available, so it was not run.
- **Times.** Every glyph of a set is generated 7 times. The table reports the first pass (cold) and the best pass,
  plus mean, median and slowest per glyph, each glyph taking its best run.
  - Native runs on the x86-64 host.
  - wasm runs in node 22.23.1. Each set gets a fresh process and instance, so the first pass includes V8's tier-up.
  - The 80-glyph screen is the first 80 distinct glyphs of a made-up point-of-sale screen in Bulgarian:
    an order, items, prices in €, a date and buttons (`SCREEN_TEXT` in `spike.py`).
- **Quality.** The LUI spike's [`compare.c`](../../spikes/lui/compare.c) runs unchanged. It sets #3's line
  "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω" at 12, 14, 16 and 24 px and at 2×, decodes MSDF exactly as
  LUI's shader does on the CPU, and compares each line with stb's exact-area coverage. The client tiles are
  placed at LUI's atlas rectangles, so the two MSDF variants differ only in the generator.
- **GPU atlas.** Tiles are packed with LUI's shelf packer: tallest first, 1 px padding, power-of-two sides. For the
  full subset it reproduces LUI's 1024×512. Coverage atlases use stb's bitmap boxes and the LUI spike's packer, and
  match its published areas.

## Results

### Code size (bytes over an empty driver, `-Os -flto`)

| target | part | stripped | gzip -9 | brotli 11 | undefined |
|---|---|---:|---:|---:|---|
| wasm32 | parser (stb_truetype) | 13,615 | 6,117 | 5,506 | none |
| wasm32 | generator | 16,454 | 7,549 | 6,933 | none |
| wasm32 | **total** (with glue) | **33,203** | **14,874** | **13,419** | none |
| arm64 | parser | 11,232 | 7,601 | 7,164 | memcpy |
| arm64 | generator | 12,752 | 9,292 | 8,938 | memcpy |
| arm64 | **total** | **25,584** | **18,387** | **17,282** | memcpy |
| x86-64 | parser | 13,000 | 8,178 | 7,870 | memcpy |
| x86-64 | generator | 15,304 | 9,686 | 9,254 | memcpy |
| x86-64 | **total** | **29,928** | **19,324** | **18,270** | memcpy |

- The glue is total − parser − generator: 3.1 KB stripped on wasm32 (1.0 KiB brotli), 1.6 KB on arm64 and x86-64.
  It reads the outline, recovers implied points, places the tile and runs the arena.
- The wasm module imports nothing. memcpy is the only undefined symbol natively.
- The parser part includes stb's CFF charstring path, because `GetGlyphShape` reaches it. A TrueType-only build
  could drop it.
- The wasm module that node runs (`-Os`, every runtime export) is 32,857 B.

### Time at 32/4 (x86-64 host; wasm32 in node 22.23.1)

| set | build | glyphs | first pass | best pass | mean per glyph | median | slowest |
|---|---|---:|---:|---:|---:|---:|---:|
| **80-glyph screen** (Bulgarian) | x86-64 `-Os` | 80 | 22.3 ms | 21.3 ms | 265 µs | 249 µs | 622 µs |
| | wasm32 `-Os` | 80 | 32.7 ms | 30.1 ms | 370 µs | 351 µs | 818 µs |
| | x86-64 `-O2` | 80 | 21.0 ms | 20.5 ms | 252 µs | 235 µs | 582 µs |
| | wasm32 `-O2` | 80 | 27.0 ms | 25.0 ms | 310 µs | 294 µs | 673 µs |
| all of `noto-bg` | x86-64 `-Os` | 178 | 45.1 ms | 44.0 ms | 245 µs | 230 µs | 875 µs |
| | wasm32 `-Os` | 178 | 65.6 ms | 61.5 ms | 342 µs | 325 µs | 1,133 µs |
| **all 738 of the subset** | x86-64 `-Os` | 738 | 236 ms | 230 ms | 310 µs | 292 µs | 1,692 µs |
| | wasm32 `-Os` | 738 | 327 ms | 320 ms | 429 µs | 416 µs | 2,121 µs |
| | x86-64 `-O2` | 738 | 218 ms | 216 ms | 290 µs | 274 µs | 1,574 µs |
| | wasm32 `-O2` | 738 | 274 ms | 270 ms | 363 µs | 352 µs | 1,810 µs |

- **wasm against native.** wasm runs at 1.2–1.4× native time.
- **Slowest glyphs.** Measured one by one, the slowest are the Cyrillic combining number signs U+0488 and U+0489
  (1.6 and 1.1 ms) and ‱ (1.0 ms). Ӝ, Ѽ, @ and U+FFFD come next at about 0.75 ms.
- **For comparison.** stb's coverage rasteriser does all 738 glyphs in 1.2 ms at 12 px, 1.4 ms at 16 px, 1.7 ms
  at 24 px and 2.8 ms at 48 px. That is 1.7–3.7 µs per glyph, natively.
- **Where the time goes.** Callgrind instruction counts over all 738 glyphs, taken outside `run.sh`:
  - sampling the field (nearest-edge search per channel, with a cubic solve per quadratic edge): 56%;
  - error correction: 42%. The clash search accounts for 37 of those points, mostly its distance check, which
    re-evaluates the field at probe points;
  - sign correction: 2%;
  - outline parsing: under 0.3%.

### Scratch RAM per glyph (static)

| part | bytes (x86-64) |
|---|---:|
| shape: 160 segments × 120 B, plus state | 19,272 |
| tile: 2,304 texels × 14 B (RGB float field, sign, stencil), plus crossings and order for 160 segments | 35,488 |
| output tile, RGB8 | 6,912 |
| raw outline and explicit-point table | 3,048 |
| stb arena | 8,216 |
| `stbtt_fontinfo` | 168 |
| **total** | **73,208** (wasm32: 73,160) |

- **Bounds from the font.**
  - Segments ≤ maxp points + 2 × contours: 112 + 2 × 9 = 130 for the subset, 78 + 2 × 5 = 88 for Bulgarian. The
    most a glyph used was 80.
  - Texels ≤ the largest tile from the `glyf` bounding boxes: 40×40 = 1,600 for the subset, 34×32 = 1,088 for
    Bulgarian.
  - The stb arena peaked at 2,126 B, against 8 KiB reserved.
- **Sized to the font.** With capacities taken from the font (1,600 texels, 130 segments, a 4 KiB arena) the job
  would be about 51 KiB for the full subset. Nothing grows with the number of glyphs. The font itself stays
  resident: 20 KiB for Bulgarian, 72 KiB for the subset.

### Quality

Field against LUI `lui-fontc` 32/4 (fdsm 0.8.0, placement fixed, LUI commit `0c3238c8`), all 736 inked glyphs:

| | texels | identical | mean \|Δ\| R / G / B | max \|Δ\| | median channel max \|Δ\| | tile size mismatches |
|---|---:|---:|---|---:|---:|---:|
| client C generator | 420,737 | **100%** | 0 / 0 / 0 | 0 | 0 | 0 |

Decoded text against stb coverage (mean |Δ| per inked pixel / max / ink ratio / solid share; stb's solid share in
brackets):

| device px | LUI `lui-fontc`, fixed | client C generator |
|---:|---|---|
| 12 (0.230) | 14.48 / 91 / 1.002 / 0.175 | 14.48 / 91 / 1.002 / 0.175 |
| 14 (0.270) | 14.79 / 96 / 0.998 / 0.232 | 14.79 / 96 / 0.998 / 0.232 |
| 16 (0.287) | 13.46 / 95 / 1.006 / 0.252 | 13.46 / 95 / 1.006 / 0.252 |
| 24 = 12 @2× (0.470) | 8.65 / 163 / 1.004 / 0.440 | 8.65 / 163 / 1.004 / 0.440 |
| 28 = 14 @2× (0.521) | 7.11 / 119 / 1.005 / 0.496 | 7.11 / 119 / 1.005 / 0.496 |
| 32 = 16 @2× (0.551) | 6.65 / 99 / 1.008 / 0.531 | 6.65 / 99 / 1.008 / 0.531 |
| 48 = 24 @2× (0.666) | 4.94 / 138 / 1.006 / 0.652 | 4.94 / 138 / 1.006 / 0.652 |

These are the LUI spike's numbers for the fixed atlas, reproduced. Top to bottom per size: stb, LUI, client C.

![Quality at 1×](msdf/quality-1x.png)

The 12 px lines, and 12 px at 2×, enlarged four times:

![Quality at 12 px, zoomed](msdf/quality-1x-zoom.png)

![Quality at 12 px @2×, zoomed](msdf/quality-2x-zoom.png)

### Determinism (every glyph, against x86-64 `-O2`)

| build | `noto-subset` (738) | `noto-bg` (178) | failures |
|---|---|---|---:|
| x86-64 `-Os` | identical | identical | 0 |
| wasm32 `-Os` (node) | identical | identical | 0 |
| wasm32 `-O2` (node) | identical | identical | 0 |
| x86-64 `-O2 -march=x86-64-v3 -ffp-contract=fast` (control) | 178 glyphs differ | 34 glyphs differ | 0 |

The comparison covers the dump files byte for byte, tiles and plane bounds. The FMA control shows that the flag
matters. arm64 was not run.

### Whole text path (font + parser + generator + shader)

| path | font | parser + generator + glue | shader (`quad_msdf.wgsl`) | **total** |
|---|---:|---:|---:|---:|
| Bulgarian + ASCII, web (brotli) | 10.7 KiB | 13.1 KiB | 0.9 KiB | **24.7 KiB** |
| Bulgarian + ASCII, native x86-64 (raw) | 20.3 KiB | 29.2 KiB | 3.0 KiB | **52.6 KiB** |
| Bulgarian + ASCII, native arm64 (raw) | 20.3 KiB | 25.0 KiB | 3.0 KiB | **48.3 KiB** |
| 738-glyph subset, web (brotli) | 31.8 KiB | 13.1 KiB | 0.9 KiB | **45.8 KiB** |
| 738-glyph subset, native x86-64 (raw) | 71.9 KiB | 29.2 KiB | 3.0 KiB | **104.1 KiB** |
| 738-glyph subset, native arm64 (raw) | 71.9 KiB | 25.0 KiB | 3.0 KiB | **99.9 KiB** |
| *reference: LUI offline atlas, subset, web* | | | | *374 KiB* (363 atlas + 11 metrics) |
| *reference: stb coverage, subset, web* | | | | *41 KiB* (32 font br + 9 stb gz) |

- **Font sizes.** The Bulgarian font is 20,828 B raw, 11,667 B gzip and 10,951 B brotli. Its `glyf` + `loca` are
  13.2 KB and its GPOS 6.1 KB. The subset is 73,632 B raw, 35,827 B gzip and 32,543 B brotli.
- **Shader.** It is the LUI spike's `quad_msdf.wgsl`: 3,085 B raw, 1,025 B gzip, 917 B brotli.

### GPU atlas for one screen

The 80-glyph Bulgarian screen packs into 256×256 RGBA8, which is **256 KiB**. WebGPU has no RGB8 format. The tiles
fill 63% of it. That one atlas serves every size and zoom.

![The on-demand atlas of the 80-glyph screen](msdf/screen-atlas.png)

| glyphs | MSDF 32/4 (RGBA8) | stb coverage per size (R8): 12 px | 14 px | 16 px | 24 px | 32 px | 48 px |
|---|---|---:|---:|---:|---:|---:|---:|
| 80-glyph screen | 256×256, 256 KiB | 8 KiB | 16 KiB | 16 KiB | 32 KiB | 64 KiB | 128 KiB |
| all of `noto-bg` (176 inked) | 512×256, 512 KiB | 16 KiB | 32 KiB | 32 KiB | 64 KiB | 128 KiB | 256 KiB |
| all of the subset (736 inked) | 1024×512, 2 MiB | 128 KiB | 128 KiB | 128 KiB | 256 KiB | 512 KiB | 1 MiB |

## Gains and losses of option A

**Gains**
- **Web bytes.** The MSDF path costs 24.7 KiB brotli for Bulgarian + ASCII and 45.8 KiB for the full subset,
  against 374 KiB for LUI's offline atlas. That is within about 5 KiB of stb coverage's 41 KiB. Both fit the
  150 KiB web budget, which the offline atlas alone exceeds.
- **Nothing precomputed.** There is no atlas build step, no PNG, no metrics file and no PNG decoder on native.
  Advances, bounds and GPOS kerning come straight from the font, and stb's kerning matches a fontTools reference
  on every pair.
- **An atlas of what is used.** One 80-glyph screen takes 256 KiB of GPU memory instead of the full atlas's 2 MiB,
  and the atlas grows only as new glyphs appear.
- **Same quality as LUI.** The output is byte-identical to `lui-fontc` with the placement fix, so everything the LUI
  spike measured about rendering carries over. Zoom, rotation and animated scale stay free.
- **Reproducible bytes.** Native and wasm give the same tiles, so golden tests of glyph tiles can run on any
  target.
- **Small, bounded RAM.** 73 KB of static scratch, about 51 KiB if sized to the font, and independent of how many
  glyphs a screen uses. There is no heap. The decoded-atlas problem of the offline path (2 MiB for a whole PNG) is
  gone.
- **No failures.** All 738 + 178 glyphs generate. None overflows the static capacities.

**Losses**
- **First-screen latency.** 80 new glyphs cost 21–22 ms natively and 27–33 ms in wasm, about two frames at 60 Hz.
  stb coverage costs about 0.2 ms for the same glyphs at one size. A new script or a burst of rare glyphs costs
  0.25–0.45 ms each, and the worst glyph 1.6–2.1 ms. A UI would have to spread generation over frames, run it in
  a worker, or draw with coverage until the field is ready. Glyph count, not size, sets the cost, because the
  field is always 32 px.
- **GPU memory per screen.** 256 KiB RGBA8 for the 80-glyph screen. Coverage needs 8–32 KiB per size at 12–24 px,
  about 56 KiB for a screen that uses 12, 16 and 24 px. MSDF only breaks even when a screen uses many sizes or
  zooms.
- **Softness at 12–16 px.** It is unchanged from LUI: a mean |Δ| of 13.5–14.8 against stb, and a solid share of
  0.175 against stb's 0.230 at 12 px. From 24 device px up it is close to stb (4.9–8.7).
- **Code.** The path adds about 8 KiB brotli of generator and glue on top of the stb parser (13.4 KiB brotli in all
  on wasm). It is 1,600 lines of generator C, plus 500 of glue, held to fdsm's behaviour, including fdsm's floating-point choices (f32 for the
  stored field and the error-correction tests).
- **Determinism has to be guarded.** `-ffp-contract=off` and our own trig and cube root are load-bearing, and
  arm64 is still unverified by a run.
- **stb's integer outlines.** These need the `glyf` flag reader to recover exact implied points. Without it,
  outputs drift from fdsm. Rendering barely changes, but the channels are coloured differently.
- **Artefacts.** None beyond LUI's: the output is the same field.

## Reproduce

The study code was removed from the tree; it stays in the history at commit `01b92d512`.

```sh
LUI_ROOT=/path/to/simple-business/lui JUI_MSDF_CACHE=/some/empty/dir spikes/msdf/run.sh
```

The script does the following:
1. Fetches stb_truetype at `21866938` and Noto Sans unhinted by SHA-256. It builds a venv (fontTools 4.69.1,
   brotli 1.2.1, Pillow 12.0.0, NumPy 2.3.5) and cuts both fonts.
2. Copies LUI's `lui-fontc` from `LUI_ROOT`, adds the subset's charset ranges as the LUI spike does, builds it with
   cargo and generates the 32/4 reference atlas.
3. Builds the size drivers for three targets, the wasm runtime and the x86-64 harness (`-Os`, `-O2` and the FMA
   control), plus `compare.c` and a kerning dump.
4. Dumps every glyph from each build, compares them byte for byte and against LUI's tiles, times the three glyph
   sets, checks kerning, renders, and writes `results.json` and `tables.md` in the cache and the PNGs into
   `docs/spikes/msdf/`.

A run from an empty cache takes about 50 s, most of it the cargo build. Sizes, tiles and images are
byte-identical between runs. Times vary by a few percent; wasm first passes vary more.
