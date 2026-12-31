# Spike: what JUI reuses from LUI (MSDF text, shaders)

*2026-12-18 · follows #3 (text stack) and #5 (WGSL toolchain) · reproduce with [`spikes/lui/run.sh`](../../spikes/lui/run.sh)*

LUI ("LimitlessUI") is our earlier GPU UI engine in Rust, in the private `simple-business` repository. It got a long
way towards JUI's shape: an HTML and Tailwind subset becomes binary primitives, and one WGSL fragment shader draws
them on WebGL2 (WGSL lowered to GLSL), wgpu native, Android and Apple. Its text is an **MSDF atlas built offline**.
The owner asked whether JUI should take that atlas and some of LUI's shader. This spike inventories LUI, rebuilds
LUI's own atlas generator on the subset font from #3, and measures MSDF against the stb_truetype coverage atlas
that #3 recommended.

LUI was read from a `simple-business` checkout at commit `63f23107` (2026-10-14). The newest `lui/` commit on the
repository's main branch is `ec639c1b` from the same day. It differs only in test consolidation and doc labels: the
text, shader and raster code read here is identical. Paths below are relative to the `lui/` tree. No LUI source is copied into this
repository. [`run.sh`](../../spikes/lui/run.sh) builds LUI's generator from a checkout that you pass in.

## Answer

**Keep stb_truetype coverage for 0.1 (option b). Do not ship MSDF in 0.1.** MSDF alone costs more than the whole web
budget and eight times the GPU memory or more, and it draws 12–16 px UI text softer than stb does.

| Noto Sans subset (738 codepoints, 736 inked glyphs) | (a) MSDF only, LUI settings 32/4 | (b) stb coverage, per size on demand | (c) both: MSDF ≥24 px and zoom, stb below |
|---|---:|---:|---:|
| Disk, native: atlas or font + metrics + decoder code | 420 KiB PNG + 16 KiB metrics + 22 KiB kerning + 14 KiB PNG decoder ≈ **472 KiB** | 72 KiB font + 18–21 KiB stb ≈ **93 KiB** | ≈ **543 KiB** |
| Web transfer | 363 KiB (brotli of raw RGB) + 11 KiB | 32 KiB font br + 9 KiB stb gz = **41 KiB** | ≈ 415 KiB |
| GPU texture | **2,048 KiB** (1024×512 RGBA8: WebGPU has no RGB8 format) | 128 KiB per size for the whole subset at 12–16 px, 256 KiB at 20–24 px; a shared 512×512 R8 page (256 KiB) holds a UI's working set | ≈ 2.3 MiB |
| Library CPU RAM | ~16 KiB metrics, plus 2 MiB if the PNG is decoded whole with stb_image (a streaming decoder into the staging buffer is needed to stay ≤1 MiB) | 27 KiB stb heap peak, plus the 72 KiB font on the web | sum of both |
| Rasteriser at run time | none (no glyph outlines needed; cmap, advances and kerning still are) | stb rasteriser, 1.2–2.8 ms for all 738 glyphs per size | both |
| Quality at 12–16 px (mean \|Δ\| per inked pixel vs stb, solid-pixel share) | 13.5–14.8 after fixing a LUI placement bug (21–25 as LUI ships); solid share 0.175 vs 0.230 at 12 px | reference | as (b) |
| Quality at ≥24 device px | 4.9–8.7, ink within 1% | reference (exact area coverage) | as (a) |
| Zoom, rotation, animated scale | free | re-rasterise: ~0.1 ms for a 40-glyph working set | free above N |

For scale, stb and unhinted FreeType differed by 6.1–7.3 on the same measure in #3, and the eye could not tell those
lines apart.

**What JUI should take from LUI now:**
- the shader's rounded-rect SDF, coverage and sRGB helpers, and its closed-form Gaussian box shadow, as WGSL text
  (#21);
- the CPU-rasteriser design, which mirrors the shader function by function (#22);
- the preview method: a CPU twin of the exact shader decode that renders quality-gate PNGs (#18);
- the test and replay patterns listed in the [inventory](#inventory).

**Keep for later:** LUI's atlas compiler `lui-fontc`, as an offline Rust tool under `tools/`, and its MSDF decode
in WGSL (9 lines). Use them only if 0.5 Charts needs continuous zoom or rotation. Even then, compare MSDF with Slug
first; the research report already proposes Slug for zoomable charts.

## What LUI's text is

- **Generator.** `engine/lui-fontc` (1,136 lines of Rust plus a 166-line test) compiles a TTF into `atlas.png`
  (3-channel MSDF) and `metrics.json`, offline, at build time.
  - It uses [`fdsm`](https://gitlab.com/Kyarei/fdsm) 0.8.0, a pure-Rust port of Chlumský's msdfgen (MIT), with
    `fdsm-ttf-parser` (MIT) and `ttf-parser` (MIT/Apache-2.0). It is not msdfgen itself and adds no C++ toolchain.
  - Per glyph it runs `edge_coloring_simple`, `generate_msdf`, msdfgen's error correction (`correct_error_msdf`) and
    `correct_sign_msdf`. It then shelf-packs the tiles tallest first into a power-of-two atlas with a 1 px gutter.
  - Defaults: `glyph_px = 32` (em size in atlas pixels), `px_range = 4` (distance range in atlas pixels).
  - Charsets: `latin-cyrillic` (600 codepoints, no Greek), `latin`, and a 20-icon Lucide subset with a name→glyph
    map.
- **Metrics.** Schema v1 (`engine/lui-fontc/src/metrics.rs`) is keyed by glyph id. Each glyph has an atlas rect in
  pixels (top-left origin), plane bounds in em (baseline origin, y up) and an advance in em. The file also holds a
  codepoint→glyph cmap, the font's ascent, descent and line gap, and `px_distance_range` and `glyph_px`, from which
  the shader derives its range.
- **Shader.** The glyph branch of `harness/lui-shader-contract/src/shader.wgsl` (lines 1039–1068, `median3` at
  361–365) does three things:
  - samples the atlas with `textureSampleLevel` (bilinear);
  - takes the median of RGB;
  - computes `coverage = clamp((sd − 0.5) · spr + 0.5, 0, 1)`, where `spr = px_range · font_px / glyph_px · dpr ·
    zoom`.

  The CPU twin `engine/lui-fontc/src/decode.rs` uses the same maths for the preview PNGs.
- **Run time.** Everything else in LUI's text runs on **cosmic-text** 0.19: shaping, wrapping, bidi, line clamp and the
  editor. The crates involved are `engine/lui-text` (6,969 lines), `lui-raw-text` (1,597), `lui-raw-text-para`
  (1,493) and `lui-raw-text-height` (835). The runtime loads the TTF as well as the atlas, because cosmic-text shapes
  from it.
- **Asset sizes.** LUI shipped Lato in three weights at 1024×512 per weight, about 544 KB of PNG and 173 KB of JSON
  each. The fonts and atlases came to ~4.19 MB until a later campaign moved them out of the wasm into fetched assets
  (`harness/docs/campaign-4-pload-font-externalization.md`). Its slim wasm was still 3.5 MB.

### Known MSDF weaknesses, and what LUI did about each

| Weakness | LUI's answer | Evidence |
|---|---|---|
| Corner "clash" artefacts (spurious pixels at the 'x' crossing, the 'k' fork, the centre of Ж) | **Solved.** It added msdfgen's error-correction pass before sign correction. | `harness/docs/high-zoom-msdf-text-fix.md` |
| AA ramp too narrow on HiDPI | **Solved.** `spr` is multiplied by `dpr · zoom`, not by zoom alone. | same file |
| No hinting; soft and thin strokes at ≤12 px | **Not solved.** It was accepted as "slightly soft" at 12 px. There is no pixel snapping and no coverage fallback below N px. | `harness/docs/campaign-2-a1a-font-weights.md`; this spike measures it below |
| Drift against browser text | **Not solved.** Pixel diffs of 0.9–2.7% against Chrome were classified as an "MSDF approximation gap". | `harness/spec/browser_css_oracle_native_text_raster_root_cause.md` |
| Glyph placement (found here) | **Bug, not known in LUI.** See below. | this spike |

**A placement bug in `lui-fontc`.** Each tile is `ceil(glyph size + px_range)` atlas pixels, but the plane bounds
use the exact glyph box plus the margin. The quad then maps the whole rounded-up tile onto the smaller plane box. The
extra rows sit at the top of the tile (fdsm renders y-up, and LUI flips on blit), and the extra columns sit at the
right. So every glyph is drawn slightly squeezed and shifted down:
- Over Noto's 736 tiles the slack is 0.50 atlas px on average and 0.99 at most, per axis.
- That is up to 0.37 px at 12 px and 1.5 px at 48 px, different for each glyph.
- The fix is two lines: derive `right = left + w / glyph_px` and `top = bottom + h / glyph_px`, or pad the glyph box
  to whole pixels before generating.

It accounts for most of the difference between "LUI as shipped" and "fixed" in the quality table.

## Method

- **Font.** The #3 subset: Noto Sans 2.015 unhinted, with the same `pyftsubset` codepoints and the `kern-only`
  profile. That gives 760 glyphs in the font, 738 mapped codepoints and 736 glyphs with ink. Inter 4.1 is measured
  for sizes only.
- **LUI's generator, unchanged except for its charset.** `run.sh` copies `engine/lui-fontc/src` from the checkout you
  pass as `LUI_ROOT` into the cache. It adds a standalone `Cargo.toml` pinning LUI's lockfile versions (fdsm 0.8.0,
  fdsm-ttf-parser 0.2.0, ttf-parser 0.25.1, nalgebra 0.34.2, image 0.25.10). It then appends the subset's extra
  ranges (Greek, U+2030–203A, ₴, ₽, №, −, U+FFFD) to the `latin-cyrillic` charset and builds with cargo in under
  15 s. No Bazel or Buck is needed.
- **Atlases.** Three settings per font:
  - 32/4, LUI's default;
  - 24/3;
  - 16/2.
- **Quality.** [`compare.c`](../../spikes/lui/compare.c) renders on the CPU. Lavapipe was not needed, and the real
  GPU was not touched.
  - It sets #3's string, "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω", at 12, 14, 16 and 24 px and at the
    same sizes at 2× (24, 28, 32 and 48 device px).
  - It uses #3's layout: stb advances and GPOS pair kerning, em-size scale and integer glyph origins. Both methods
    therefore place every glyph at the same origin.
  - The stb line uses stb_truetype's exact-area coverage.
  - The MSDF lines port LUI's decode literally: quad from plane bounds, pixel centre to atlas pixel, bilinear sample
    with the −0.5 texel shift, `median3`, then `spr` as in the shader.
  - Measures per line, against the stb line:
    - mean absolute difference per inked pixel (0–255, a pixel counts if either line inks it);
    - maximum difference;
    - ink ratio: total MSDF ink over total stb ink;
    - solid share: inked pixels above 80% coverage, a sharpness proxy.
- **Variants rendered:**
  - MSDF 32/4 as LUI ships it;
  - MSDF 32/4 with the placement fix;
  - MSDF 16/2 with the placement fix.
- **stb atlas sizes.** The same program shelf-packs stb bitmaps of every glyph, and of the 40-glyph sample, per pixel
  size. It reports the smallest power-of-two atlas (height ≤ 2 × width) and times stb's rasterisation (x86-64 host,
  `-O2`, mean of 5).
- **Compressed sizes:**
  - PNG is measured as `lui-fontc` writes it and as Pillow writes it with `optimize`;
  - gzip is level 9 and brotli is quality 11, both of the raw RGB;
  - packed metrics are 4 B per cmap entry plus 18 B per glyph: rect 4×u16, plane bounds 4×i16, advance u16.
- **Shader.** [`quad_msdf.wgsl`](../../spikes/lui/quad_msdf.wgsl) is spike #5's `quad.wgsl` plus LUI's decode, a
  14-line diff. It adds a `shape.z = 2` mode that reads an RGBA8 MSDF texture at binding 3 with the range in `shape.w`.
  naga 31.0.1 validates it and emits 6,268 B of SPIR-V, against 5,400 B for `quad.wgsl` in #5. It was not run on a
  device.

## Results

### MSDF atlas sizes (LUI's `lui-fontc`, KiB)

| font, glyph_px/px_range | atlas (RGB) | fill | raw | GPU RGBA8 | PNG as lui-fontc writes it | PNG optimised | raw gz | raw br | metrics.json (raw → br) | packed metrics | build |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Noto 32/4 (LUI default) | 1024×512 | 0.80 | 1,536 | 2,048 | 646.0 | 420.0 | 539.3 | 362.9 | 209 → 10.7 | 15.9 | 0.5 s |
| Noto 24/3 | 1024×512 | 0.46 | 1,536 | 2,048 | 423.3 | 280.7 | 316.0 | 225.2 | 209 → 10.5 | 15.9 | 0.3 s |
| Noto 16/2 | 512×512 | 0.42 | 768 | 1,024 | 230.3 | 156.3 | 150.7 | 115.6 | 209 → 10.4 | 15.9 | 0.1 s |
| Inter 32/4 | 1024×512 | 0.79 | 1,536 | 2,048 | 629.0 | 366.5 | 474.9 | 305.9 | 209 → 11.8 | 15.4 | 0.4 s |
| Inter 24/3 | 1024×512 | 0.45 | 1,536 | 2,048 | 412.8 | 247.6 | 281.7 | 196.5 | 209 → 11.6 | 15.4 | 0.3 s |
| Inter 16/2 | 512×512 | 0.41 | 768 | 1,024 | 224.4 | 139.5 | 136.2 | 100.9 | 209 → 11.5 | 15.4 | 0.1 s |

![A 256×128 crop of the Noto 32/4 MSDF atlas](lui/msdf-atlas-crop.png)

- **Atlas size.** A distance field barely compresses. The best web form of the LUI-default atlas is 363 KiB (raw
  RGB served with brotli), against 32 KiB for the whole font.
- **Packing.** The power-of-two packer wastes half of 24/3 and 16/2 (fill 0.42–0.46). A tight height would save up
  to 45%, but none of them fits the 150 KiB gz web budget next to the rest of JUI.
- **Run time without a rasteriser.** An offline atlas needs no glyph outlines: `glyf` + `loca` are 46 KiB of the
  72 KiB Noto subset.
- **Kerning still has to ship.** Noto's GPOS + GDEF are 22 KiB. Flattened, its 16,060 nonzero pairs would be 94 KiB;
  Inter's 59,602 pairs would be 349 KiB. So the runtime keeps a GPOS pair reader (stb has one) or a class-kerning
  table, not a flat pair list.
- **Native decode.** The atlas ships compressed, so native needs a PNG decoder. stb_image built PNG-only is 13.9 KB
  of x86-64 `.text`, but it decodes the whole image into one buffer, 2 MiB for 32/4. On the web the browser decodes
  the PNG (`createImageBitmap` → `copyExternalImageToTexture`) at no wasm cost.

### stb coverage atlas sizes (Noto subset, R8, all inked glyphs per pixel size)

| px | glyph area (px²) | atlas | GPU |
|---:|---:|---|---:|
| 12 | 49,057 | 256×512 | 128 KiB |
| 14 | 64,629 | 256×512 | 128 KiB |
| 16 | 83,645 | 256×512 | 128 KiB |
| 20 | 125,852 | 512×512 | 256 KiB |
| 24 | 175,817 | 512×512 | 256 KiB |
| 28 | 235,567 | 512×1024 | 512 KiB |
| 32 | 305,329 | 512×1024 | 512 KiB |
| 40 | 465,018 | 1024×1024 | 1 MiB |
| 48 | 664,173 | 1024×1024 | 1 MiB |

- **Atlas size.** The 40-glyph sample string needs 4–16 KiB at 12–24 px. A real UI touches a few hundred glyph×size
  pairs, so one 512×512 R8 page (256 KiB) with shelf packing and LRU eviction covers it. Inter is within one atlas
  step of Noto at every size.
- **Rasterisation time.** stb rasterises all 738 glyphs in 1.19 ms at 12 px, 1.34 ms at 16 px, 1.72 ms at 24 px and
  2.80 ms at 48 px (1.6–3.8 µs per glyph). Re-rasterising a working set for a new zoom level is a fraction of a
  millisecond, which weakens MSDF's main advantage for a UI.

### Quality (Noto, CPU, mean |Δ| per inked pixel against stb / max / ink ratio / solid share)

| device px | stb solid share | MSDF 32/4 as LUI ships | MSDF 32/4, placement fixed | MSDF 16/2, placement fixed |
|---:|---:|---|---|---|
| 12 | 0.230 | 21.4 / 93 / 0.955 / 0.158 | **14.5** / 91 / 1.002 / 0.175 | 19.6 / 104 / 0.968 / 0.086 |
| 14 | 0.270 | 24.2 / 101 / 0.958 / 0.234 | **14.8** / 96 / 0.998 / 0.232 | 19.2 / 113 / 0.945 / 0.125 |
| 16 | 0.287 | 25.4 / 124 / 0.961 / 0.257 | **13.5** / 95 / 1.006 / 0.252 | 17.0 / 101 / 0.966 / 0.181 |
| 24 (= 12 @2×) | 0.470 | 28.6 / 173 / 0.960 / 0.403 | **8.7** / 163 / 1.004 / 0.440 | 18.1 / 178 / 0.939 / 0.344 |
| 28 (14 @2×) | 0.521 | 29.9 / 201 / 0.963 / 0.433 | **7.1** / 119 / 1.005 / 0.496 | 17.1 / 148 / 0.939 / 0.378 |
| 32 (16 @2×) | 0.551 | 30.8 / 219 / 0.964 / 0.481 | **6.7** / 99 / 1.008 / 0.531 | 15.4 / 205 / 0.951 / 0.441 |
| 48 (24 @2×) | 0.666 | 34.2 / 255 / 0.962 / 0.601 | **4.9** / 138 / 1.006 / 0.652 | 12.5 / 255 / 0.967 / 0.596 |

At 1×, top to bottom per size: stb, MSDF 32/4 as LUI ships it, MSDF 32/4 with the placement fix, and MSDF 16/2
with the fix.

![Quality at 1×](lui/quality-1x.png)

The 12 px lines, enlarged four times:

![Quality at 12 px, zoomed](lui/quality-1x-zoom.png)

The same at 2×, with the image cropped at 620 px: [full](lui/quality-2x.png), [12 px at 2×, zoomed](lui/quality-2x-zoom.png).

**Judgement.**
- **12–16 px.** With the placement fixed, LUI's 32/4 field draws the same weight as stb (ink within 1%), but every
  edge is a linear ramp evaluated at the pixel centre rather than the true area. One-pixel stems and the horizontals
  of е, а and ε therefore turn grey. Solid pixels drop from 23% to 17.5% at 12 px, and the mean difference from stb
  is 13.5–14.8, twice the stb-to-FreeType gap. The text is readable but visibly softer than stb on a 1× screen.
- **24 device px and up, which includes every 2× size.** MSDF 32/4 matches stb within 4.9–8.7, as close as stb is to
  FreeType, so the difference disappears on HiDPI screens and phones.
- **As LUI ships it.** The unfixed atlas is worse at every size, because glyphs bob up to a pixel off the baseline at
  large sizes.
- **16/2.** It is softer still below 24 px and shows notches in 'g', 's', 't' and the Greek accent when magnified.
  A small field does not save MSDF.

LUI never addressed the small-size weakness. If MSDF ever ships, it needs a coverage path below about 20 px, which is
option (c).

## Inventory

Ranked by value to JUI. Line counts are `wc -l` of source.

**Licence.** LUI has no LICENSE file anywhere and no `license` field in its manifests. It is our own private code,
so the owner can relicense any part of it into JUI under ELv2. Third-party pieces are noted per row.

| # | LUI piece (path) | Lines | Depends on | Licence | Verdict for JUI |
|---|---|---:|---|---|---|
| 1 | `harness/lui-shader-contract/src/shader.wgsl`: `sd_rounded_rect` with per-corner radii (336–346), `coverage` (348–350), sRGB and `over` helpers (367–410) | ~60 of 1,342 | none | ours | **Reuse as WGSL text** in JUI's `quad.wgsl` (#21). Per-corner radii are a superset of spike #5's single radius. |
| 2 | same file: closed-form Gaussian box shadow, Evan Wallace's method (`erf_approx` … `shadow_y_sample`, 549–663) | ~115 | none | ours (the method is published) | **Reuse as WGSL text** for Card elevation (#17, #21). It is self-contained. |
| 3 | `engine/lui-raw-raster`: CPU twin of the fine pass (rect, shadow, arc, polyline, blend, atlas) | 1,490 | `lui-shader-contract` | ours | **Port to C** for #22. Copy its rule that each CPU function mirrors one shader function, and its byte-exact parity where the maths is integer-aligned. |
| 4 | `engine/lui-fontc`: offline MSDF atlas compiler, plus `decode.rs` and the preview binary | 1,136 + 166 test | fdsm 0.8.0, fdsm-ttf-parser 0.2.0, ttf-parser 0.25.1, nalgebra 0.34.2, image 0.25, serde, anyhow | ours; deps MIT, MIT/Apache-2.0, Apache-2.0 (nalgebra) | **Not in 0.1.** If MSDF lands later, **reuse as-is in Rust under `tools/`**, run at build time, with three changes: the placement fix, the charset taken from the font's cmap, and a packed C table instead of `metrics.json`. Nothing third-party ships in JUI's binaries. |
| 5 | MSDF decode in WGSL (`shader.wgsl` 1039–1068, `median3` 361–365) and its CPU twin `lui-fontc/src/decode.rs` (60) | ~35 | none | ours | **Reuse as WGSL text** when MSDF lands. It is already adapted in `spikes/lui/quad_msdf.wgsl` (a 14-line diff). Keep the dpr × zoom range fix. |
| 6 | Preview and quality-gate method (`lui-fontc/src/bin/preview.rs`, 245): render PNGs through the exact shader maths at 12–48 px | 245 | image | ours | **Idea.** #18 should gate text quality the same way, on its stb path (`compare.c` here does it). |
| 7 | Replay and digest: `harness/lui-intent-replay*` (SplitMix64, FNV-1a 64 model digest, `Divergence` report, trace minimiser), `lui-host-fixture-replay` | ~9,800 | internal | ours | **Port a minimal version to C** for #26: record and replay the ring, digest, divergence report. Add the minimiser later. |
| 8 | Test strategy: `harness/test/goldens`, parity manifests in `harness/spec`, `lui-oracle` AA-floor classifier, "never loosen a tolerance to hide a seam", byte-unchanged determinism goldens for paint-only changes | ~15,000 | Python, internal | ours | **Idea.** Use a manifest plus bless flow, lavapipe-vs-CPU parity in CI, and classify residual diff pixels (corner, glyph edge, other). |
| 9 | Icons as MSDF glyphs: the Lucide subset (`harness/fonts/lucide`, 20 icons → 1024×64 atlas, 27 KB PNG) via `lui-fontc --charset icons-lucide` | data | lui-fontc | Lucide ISC (licence file present) | **Idea for #20.** An icon font subset needs no new runtime code. JUI could rasterise it with the same stb path into the R8 atlas instead of compiling path data. Not measured. |
| 10 | Android host lessons: `hosts/lui-android` (`android_ime.rs`: insertText, preedit, key, IME hint, blur), `lui-android-wake-bridge`, the pointer and wake probes in `harness/` | ~2,500 | jni, wgpu | ours | **Idea** for #34 and #35. Confine every native call to one Looper. Keep preedit separate from commit. Treat CANCEL as different from UP. Use logcat verdict probes, each with a deliberately broken control. |
| 11 | Perf method: callgrind `Ir` with `--fair-sched=yes` cut run-to-run spread from about 11% to under 0.4%; "idle tick = zero GPU submits" (`harness/docs/instruction-count-and-idle-cpu.md`) | doc | valgrind | ours | **Idea** for #2 and #79. |
| 12 | Text runtime: `engine/lui-text`, `lui-raw-text`, `lui-raw-text-para`, `lui-raw-text-height`, `lui-text/field` (editing) | ~11,000 | **cosmic-text 0.19**, unicode-segmentation | ours, on MIT/Apache crates | **Skip the code; take ideas** for #18. Its per-paragraph shape cache has a byte cap and keeps placement out of the cache key. It falls back to Regular until a heavier weight loads, and keeps a fixed atlas geometry so it never reallocates. |
| 13 | `engine/lui-layout*` (about 12 crates, ~11,000 lines) | ~11,000 | **taffy 0.13** (f32 CSS flex and grid) | ours, on MIT crates | **Skip** for #15. It is f32 CSS, while JUI needs an integer top-down Row, Column and List. Take only the lint rules (containment, overlap, tap target) from `harness/lui-uisnap` and `lui-layout-sweep`. |
| 14 | `engine/lui-layout-textquality` (legibility lint: identity fields never truncated, minimum retained graphemes) | 312 | internal | ours | **Idea** for CI lints. |
| 15 | `engine/lui-raw-binning` and `harness/lui-spike-gpu-binning` (32 px tiles, opaque start, skip-identical) | 1,391 + 1,596 | internal, wgpu | ours | **Skip.** Instanced quads need no binning. LUI's own GPU-binning spike lost to the CPU binner (79 ms on llvmpipe at 8k primitives against about 1.1 ms). |
| 16 | `engine/lui-wgsl-lower`, `lui-raw-core-glsl` (WGSL → GLSL ES with naga, WebGL2 glue) | 404 + 771 | naga 30, web-sys | ours | **Skip** until the 0.7 WebGL2 fallback (#73). Lesson for #5: Dawn rejects the reserved words `from` and `meta`, which naga accepts. That supports keeping Chrome as the second compiler. |
| 17 | Components, style and tokens: `engine/lui-components*`, `lui-style*` (Tailwind v3.4 palette hand-typed in `lui-style/src/color.rs`) | ~8,400 | internal | ours; palette values from Tailwind (MIT) without a notice | **Skip** for #17 and #19. They are HTML-template and Tailwind machinery, and JUI compiles DTCG tokens (Ant first). |
| 18 | `hosts/lui-apple`, `hosts/lui-raw-native-render` (C ABI over `CAMetalLayer`, `CADisplayLink` tick, R32Uint pick read-back) | 2,977 | wgpu | ours | **Idea** for the later Apple port. The pick-buffer idea is not needed: JUI hit-tests on the CPU (#16). |
| 19 | Fonts: Lato in three weights (OFL 1.1) and their generated atlases; JetBrains Mono (OFL) | data | | OFL 1.1 | **Skip.** JUI uses the #3 subset of Noto Sans or Inter (both OFL). |

## Recommendation for JUI 0.1

**Option (b): stb_truetype coverage only, as #3 recommended.** The case against the alternatives:
- **(a) MSDF only** needs 363–420 KiB of atlas on the wire, which alone exceeds the 150 KiB gz web budget. It needs
  2 MiB of GPU texture, against 128–256 KiB, and it is measurably softer at 12–16 px.
- **(c) both** pays for both paths, and it only helps above 24 device px. There, stb is already exact and
  re-rasterises a working set in well under a millisecond.

MSDF earns its cost only for continuous zoom, rotation or animated scale. That is a 0.5 Charts question, and Slug is
the other candidate.

**LUI pieces to import, all our own code (private repository, no licence; the owner decides to publish them under
ELv2):**

| When | Piece (path in `lui/`) | Form in JUI | Ticket |
|---|---|---|---|
| 0.1 | `sd_rounded_rect`, `coverage`, sRGB helpers (`harness/lui-shader-contract/src/shader.wgsl` 336–350, 367–410) | WGSL text in `quad.wgsl` | #21 |
| 0.1 | Box shadow (`shader.wgsl` 549–663) | WGSL text, used for Card elevation | #21, #17 |
| 0.1 | CPU twin design (`engine/lui-raw-raster`) | C port of the same functions | #22 |
| 0.1 | Preview quality gate (`engine/lui-fontc/src/bin/preview.rs` method) | C, as `spikes/lui/compare.c` does for stb | #18 |
| 0.1 | Replay digest and divergence (`harness/lui-intent-replay`) | minimal C port | #26 |
| later | `engine/lui-fontc` (atlas.rs, charset.rs, metrics.rs, decode.rs, main.rs) | Rust tool under `tools/`, build time only, with the placement fix | 0.5 Charts (#57, #58) if MSDF is chosen |
| later | MSDF decode (`shader.wgsl` 361–365, 1039–1068) | the 14-line diff in `spikes/lui/quad_msdf.wgsl` | same |

The later `lui-fontc` import adds build-time-only third-party code: fdsm (MIT), fdsm-ttf-parser (MIT), ttf-parser
(MIT/Apache-2.0), nalgebra (Apache-2.0) and image (MIT/Apache-2.0). It needs a THIRD-PARTY note for the tool, not for
JUI's binaries. Atlases generated from an OFL font ship with that font's OFL notice.

### Ticket changes

- **#18 Text** stays on stb. Add:
  - a CPU quality gate that renders 12–24 px and 2× lines through the exact runtime maths (method of `compare.c`);
  - one shared 512×512 R8 atlas page with shelf packing and LRU, filled per size on demand;
  - glyph metrics kept in em with plane bounds derived from the rasterised box (the LUI placement bug is the warning);
  - the x-height pixel-snapping experiment from #3.

  MSDF is rejected for 0.1 on the numbers in this document.
- **#3 follow-up:** this spike confirms #3's recommendation against MSDF with measured numbers. Nothing in #3
  changes.
- **#20 Icons:** add "Lucide subset as an icon font, rasterised by stb into the text atlas" as an option to measure
  against path data. It needs no new runtime code; LUI's MSDF icon subset shows the build recipe.
- **#21 Renderer:** start `quad.wgsl` from spike #5 plus LUI's per-corner rounded-rect SDF and the box-shadow
  functions. Leave the MSDF mode out until it is needed.
- **#22 CPU rasteriser:** port LUI's raster twin design and its byte-exact policy.
- **#26 Replay:** take LUI's digest, divergence report and later trace minimiser.
- **#5 / CI shader gate:** record LUI's finding that naga accepts WGSL that Dawn rejects (`from`, `meta`). It supports
  keeping Chrome as the second compiler.
- **0.5 Charts (#57, #58):** decide MSDF (option c with N ≈ 24 device px, LUI's tool fixed) against Slug before
  building chart text. This document gives MSDF's costs.

## What was not measured

- **No GPU run of MSDF.** The decode ran on the CPU through a literal port of LUI's maths. The WGSL variant was only
  validated by naga, not drawn on lavapipe or in Chrome. Float order on a GPU would move single pixels by 1/255, not
  the conclusions.
- **No hinting comparison here.** #3 already measured FreeType hinting against stb.
- **The streaming PNG decoder** that would keep a native MSDF atlas upload under 1 MiB of library RAM was not built.
  Its size is unknown.
- **Inter quality** was not rendered. Inter atlas sizes are within 15% of Noto's.
- **LUI's own preview binary** was not run. Its pen walk has no kerning, so its PNGs would not line up with stb's.

## Reproduce

The study code was removed from the tree; it stays in the history at commit `f2b17ab33`.

```sh
LUI_ROOT=/path/to/simple-business/lui JUI_LUI_CACHE=/some/empty/dir NAGA=/path/to/naga spikes/lui/run.sh
```

The script does the following:
1. Fetches the #3 pins (stb at `21866938`, Noto Sans and Inter by SHA-256), builds a venv (fontTools 4.69.1, brotli
   1.2.1, Pillow 12.0.0) and subsets the fonts.
2. Copies and builds LUI's `lui-fontc` with cargo, then generates six atlases.
3. Builds `compare.c` against stb, measures and renders.
4. Builds a PNG-only stb_image for its size, and validates `quad_msdf.wgsl` if `NAGA` is set.
5. Writes `results.json` and `tables.md` in the cache and the PNGs into `docs/spikes/lui/`.

The whole run takes about 20 s after the first fetch. Sizes and images are byte-identical between runs. Times vary.
