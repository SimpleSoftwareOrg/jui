# Spike: fonts from the platform, or fetched, instead of fonts inside the binary

*2026-12-18 · ticket #100 · follows #3, #97 and #99 · reproduce with [`spikes/fonts/run.sh`](../../spikes/fonts/run.sh)*

The owner asked whether JUI can use a font the platform already has, or one from a commonly cached source, instead of
shipping one. He later added a second option to compare head to head: **fetch fonts separately, from our own server, in
their own cached request.** That option also supports custom fonts, including fonts a user uploads.

This spike looks at both. It measures every web path in headless Chrome 159 with the GPU turned off, and sources the
Safari and Firefox facts. It reads Android's and GNOME's own font files with stb_truetype and checks what this Linux
box resolves. It then models time to first text from sourced network numbers.

## Answer

**There is no commonly cached font any more, so "no font bytes at all" means the browser's own `fillText`.** It works
in a worker and is fast: 9–13 µs per glyph. With `textRendering = 'geometricPrecision'` it draws within 10/255 of
stb_truetype. Pair kerning can be recovered exactly with `measureText`. But it cannot be replayed: the font is
whatever the device resolves, and JUI never sees its bytes or glyph ids. **So the primary source should be the owner's
option: our own fonts, fetched same-origin in script chunks and cached for good.** It costs 15–27 KiB once
(Latin + Cyrillic, brotli). On median Bulgarian links that is about 2 ms, it is free on every later visit, and it
gives the same pixels on every device. `fillText` and system fonts become the fallback for codepoints the chunks do
not cover.

| platform | first source | fallback order | bytes JUI ships |
|---|---|---|---|
| **Web** | fetched font chunks (same origin, content-hashed URL, `immutable`), preloaded next to the wasm. stb draws coverage; the 0.5+ SDF/MSDF option uses the same outlines | 1. chunk for the script, fetched on first use of a missing codepoint (unicode-range); 2. `fillText` in the render worker (`system-ui`, `geometricPrecision`) into the same atlas, marked non-deterministic in the log; 3. tofu | wasm: stb 9.2 KiB gz (#3), plus 0.8 KiB gz for the EDT SDF if fields are used. Font, separate and cached: Latin 14.0 + Cyrillic 14.9 KiB br, or 26.8 KiB as one Latin + Cyrillic file; Greek 7.3 KiB on demand |
| **Android** | the same chunks, fetched from the server and cached in the app's cache directory | 1. system font file from `AFontMatcher` → stb (glyf or CFF; static or the default instance of a variable font); 2. tofu. Emoji: see [Android](#android) | stb 18.0 KiB arm64 (#3) + chunks as data, about 27 KiB per weight. Material needs Regular and Medium |
| **Linux** | the same chunks, cached on disk | 1. fontconfig, loaded at run time with `dlopen` (`FcFontMatch` → file → stb); 2. tofu | stb 21 KiB x86-64 (#3) + chunks. fontconfig is a 338 KB system library, not shipped |
| Apple (later) | the same chunks | CoreText outlines (`CTFontCreatePathForGlyph`) | not measured |

- **A user's custom font** is converted once on the server into the same chunk format. Clients never parse an
  untrusted font file. See [Custom fonts](#custom-and-user-uploaded-fonts).
- **Goldens and replay** use only pinned chunks. A run that drew any glyph from `fillText` or a system file says so in
  the log header. See [Determinism](#determinism-and-replay).

### The web options

| option | support (Dec 2026) | permission | quality vs stb at 12–16 px (mean \|Δ\|/255) | CPU per 80-glyph screen, this desktop | bytes | replayable |
|---|---|---|---|---|---|---|
| **Fetched chunk + stb coverage** | everywhere (wasm) | none | reference (stb) | **0.16–0.26 ms** in wasm, + InitFont ≤ 0.13 ms once | 15–27 KiB br once, then cached | yes |
| **`fillText` coverage in the worker** | OffscreenCanvas 2D: Chrome 69, Firefox 105, Safari 16.4; `textRendering`: Chrome 99, Firefox 116, Safari TP only | none | **10.1–10.6** with `geometricPrecision`; 27.6–32.5 with the default, which is hinted on Linux | 0.69–0.76 ms per glyph cell, 0.27–0.40 ms as one sheet | 0 font bytes; about 1 KiB of JS glue (estimate) | no |
| `fillText` 64 px → single-channel SDF (EDT), field 32/4 | as above | none | 15.7–16.7, same as an SDF from stb's own 64 px raster (15.6–16.4) | 2.5 ms raster + 18.7 ms EDT = **21 ms** | 0.8 KiB gz EDT | no |
| Fetched chunk + MSDF from outlines (#99) | everywhere | none | 13.5–14.8 (LUI fontc 32/4, placement fixed) | LUI fontc as a stand-in: 0.65–0.90 ms per glyph native, so **52–73 ms** | chunk + generator (#99 measures it) | yes |
| Local Font Access, `queryLocalFonts()` | Chrome and Edge desktop 103+ only; not Android, Firefox or Safari | **prompt** (`local-fonts`), needs a user gesture (measured: `SecurityError: User activation is required.`), Window only | as stb on the returned bytes | | 0 | yes, if the bytes are hashed |
| Google Fonts / Bunny / Fontsource CDN | everywhere, `Access-Control-Allow-Origin: *` | none | as stb, after a woff2 decoder | | Noto Sans woff2: Latin 12.8 + Cyrillic 6.9 KiB, plus a Brotli + woff2 decoder in wasm | yes |
| HTML-in-Canvas (`drawElementImage`, `drawElementImageToTexture`) | Chrome 157+ only (present in 159, measured); WebKit supports it, Firefox has no signal | none | browser text | needs the main-thread DOM for every text change | 0 | no |

**The CDN verdict: no shared cache exists any more.** Every major browser keys its HTTP cache by top-level site:
- Chrome since 86 (2020);
- Firefox since 85 (2021);
- Safari since about 2013.

Chrome's one proposal to share very popular resources across sites leaves fonts out by design, and it is still
"Proposed". A Google Fonts file cached on another site therefore never helps a JUI page.

Fetching from a CDN would add two costs:
- **A third party.** The CDN receives every visitor's IP address, and in the EU that has been litigated (below).
- **woff2.** CDNs serve only woff2, which needs Brotli. `DecompressionStream('brotli')` exists in Firefox 147 and
  Safari 18.4 but not in Chrome: it was measured as absent in Chrome 159. So the wasm would need a Brotli decoder,
  whose static dictionary alone is 120 KiB, plus woff2's glyf reconstruction.

A same-origin TTF served with `Content-Encoding: br` gets the same compression from the browser's network stack for free.

### Time to first text: fetched font against `fillText`

| link (source) | RTT | down | Latin + Cyrillic chunk, 26.8 KiB br, fetched in parallel with the wasm | for scale: 150 KiB wasm budget | Greek chunk on demand (7.3 KiB): 1 RTT + transfer |
|---|---:|---:|---:|---:|---:|
| Lighthouse "Slow 4G" ([throttling.md](https://raw.githubusercontent.com/GoogleChrome/lighthouse/HEAD/docs/throttling.md)) | 150 ms | 1.6 Mbps | +134 ms | 750 ms | 187 ms |
| WebPageTest "4G" ([connectivity profiles](https://raw.githubusercontent.com/catchpoint/WebPageTest/master/www/settings/connectivity.ini.sample)) | 170 ms | 9 Mbps | +24 ms | 137 ms | 177 ms |
| WebPageTest "LTE" | 70 ms | 12 Mbps | +18 ms | 102 ms | 75 ms |
| WebPageTest "Cable" | 28 ms | 5 Mbps | +44 ms | 246 ms | 40 ms |
| Bulgaria mobile, Opensignal Q4 2025 (secondary, [report](https://insights.opensignal.com/reports/2026/01/bulgaria/mobile-network-experience)) | not found | 90–114 Mbps | +2.4 ms | 14 ms | RTT + 0.6 ms |
| Bulgaria fixed, Internet Society Pulse 2026 ([report](https://pulse.internetsociety.org/reports/bg)) | not found | 98.8 Mbps | +2.2 ms | 12 ms | RTT + 0.6 ms |
| warm visit (HTTP cache, `immutable`) | 0 | | 0 network; a disk-cache read takes from under 8 ms to over 100 ms median depending on the device ([Hearne 2020](https://simonhearne.com/2020/network-faster-than-cache/)) | same | 0 |

- **Model.** The font goes on the same HTTP/2 or HTTP/3 connection as the wasm, so on a link limited by bandwidth it
  adds only its own bytes. Time per byte is size × 8 / throughput. Bulgarian latency was not found in any source
  that could be read.
- **Real round trips are longer than speed-test latency.** Chrome's own field data put the p75 RTT of phone visits to
  web.dev at 230 ms ([CrUX, 2025-02](https://developer.chrome.com/blog/crux-2025-02)).
- **Cold caches are common.** Facebook found an empty cache for 44.6% of users and 25.5% of requests
  ([2015](https://engineering.fb.com/2015/04/13/web/web-performance-cache-efficiency-exercise/)). Safari also deletes
  script-writable storage, Cache Storage included, after 7 days without interaction
  ([WebKit, 2020](https://webkit.org/blog/10218/full-third-party-cookie-blocking-and-more/)). HTTP cache entries are
  not script-writable and are not covered by that rule.

| CPU to build an 80-glyph screen (measured on this desktop; a phone is about 4× slower, Lighthouse's CPU multiplier, which is an assumption here) | desktop | phone (×4) |
|---|---:|---:|
| `fillText` coverage at 16 px, cell by cell with `getImageData` | 0.69–0.76 ms | ~3 ms |
| fetched font, stb coverage at 16 px (wasm) | 0.16–0.26 ms | ~1 ms |
| `fillText` at 64 px + EDT SDF in wasm | 21 ms | ~85 ms |
| fetched font, stb at 64 px + EDT SDF in wasm | 19 ms | ~76 ms |
| fetched font, MSDF from outlines (LUI fontc stand-in: 0.48–0.67 s for 738 glyphs, native, one thread) | 52–73 ms | ~210–290 ms, more in wasm |

**Verdict on the owner's claim ("in most places it might even be faster").** It holds for coverage text on any warm
visit. It also roughly holds on a cold visit over median Bulgarian mobile or fixed links: 2.2–2.4 ms of transfer,
against the 0.5 ms of CPU that stb saves over `fillText`. On a slow 4G link it costs about 130 ms more on the first
visit only. With distance fields, the field build dominates and costs the same whichever source drew the raster. MSDF
from outlines costs about three times the EDT SDF, which is #99's question.

## Web: what was measured

Chrome 159.0.8154.107, headless, `--disable-gpu`, so Canvas 2D ran on the CPU. A worker with an OffscreenCanvas
(`willReadFrequently: true`) drew into cells. The page was cross-origin isolated, giving a 5 µs timer.

The font was the #3 Noto Sans subset (Latin + Cyrillic + Greek, kern-only, 760 glyphs), loaded with `FontFace` into
`self.fonts` in the worker. Loading took 1.0–1.7 ms.

### Which font a worker gets

| `font` family | resolved by width to | note |
|---|---|---|
| `sans-serif` | Liberation Sans (same width as `Arial`, `Helvetica`) | Chrome's default sans-serif setting is Arial, which fontconfig aliases to Liberation Sans |
| `system-ui` | DejaVu Sans | this is what `fc-match sans-serif` returns on this box |
| `ui-sans-serif`, `Noto Sans`, `Roboto`, `Segoe UI`, `Inter` | the fallback face (same width as a non-existent family) | not installed, or the keyword is not supported |
| Ant Design's `fontFamily` token (whole stack) | Liberation Sans | the first installed entry is Arial |
| `JuiNoto` (FontFace in the worker) | the subset | a worker does not see the document's web fonts (HTML spec); it must load its own |

**`sans-serif` and `system-ui` give different fonts on the same machine,** and neither is what Ant Design's stack
picks first on other systems. "The browser's default font" is therefore not one thing.

Safari exposes only fonts shipped with the OS, not user-installed ones. Firefox restricts fonts in private windows
and under resistFingerprinting
([Mozilla intent to ship](https://groups.google.com/a/mozilla.org/g/dev-platform/c/VlJ1hvCvFE4)). Whether `system-ui`
works in a worker canvas in Safari and Firefox has no source and needs a device run.

### Metrics, kerning, glyph ids

- **`TextMetrics` in Chrome 159**, measured:
  - `width`, all four `actualBoundingBox*`, `fontBoundingBoxAscent/Descent`, and `hanging`, `alphabetic` and
    `ideographic` baselines are present.
  - The bounding boxes come back as whole pixels at 64 px; `width` is fractional.
  - `emHeightAscent/Descent` are absent; Chrome has them behind a flag only.
- **Support elsewhere** ([BCD](https://raw.githubusercontent.com/mdn/browser-compat-data/main/api/TextMetrics.json)):
  - `actualBoundingBox*`: Chrome 77, Firefox 74, Safari 11.1.
  - `fontBoundingBox*`: Chrome 87, Firefox 116, Safari 11.1.
  - Baselines: Chrome 118, Firefox 116, Safari 11.1.
  - `fontKerning`: Chrome 99, Firefox 104/105; Safari Technology Preview only.
- **Pair kerning is fully recoverable.** At 64 px, for every ordered pair of the 39 distinct sample characters plus
  space (1,600 pairs), the measured `width(ab) − width(a) − width(b)` was compared with stb's GPOS pair value for the
  same font.
  - All 1,600 agreed within 0.02 px, and 74 pairs were non-zero.
  - With `fontKerning = 'none'` every delta was zero.
  - For all three families, the width of the whole line equalled the sum of single widths plus measured pairs within
    0.004 px. So for Latin, Cyrillic and Greek, Chrome applies only pair kerning, and a JUI-side pair cache
    reproduces its layout.
  - Cost: one `measureText` takes 0.2–2 µs, depending on warm-up.
- **No glyph ids.** Canvas exposes advances and boxes, never glyph ids or clusters.
  - Chrome's "Enhanced Canvas TextMetrics" (`ctx.shapeText()` → glyph runs, clusters, selection rects) has an
    intent to ship but no milestone, and is absent in 159 (measured). Firefox gives no signal; WebKit is neutral and
    sketching its own
    ([chromestatus](https://chromestatus.com/feature/5075532483657728)).
  - So with `fillText`, JUI caches glyphs by codepoint, not glyph id. That is fine without a shaper.
  - The caret and selection come from JUI's own advances.
  - Graphemes come from `Intl.Segmenter` (Chrome 87, Firefox 125, Safari 14.1; present in the worker, measured).
  - Line breaking stays JUI's own: `granularity: 'line'` is a Stage 1 proposal and threw in Chrome 159 (measured).

### Quality

The method of #97 (`compare.c`) is reused:
- **Sample:** "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω".
- **Layout:** stb advances and GPOS kerning, integer pen origins, so every method draws each glyph at the same
  origin.
- **Measures**, against stb coverage at the target size: mean |Δ| per inked pixel, maximum, ink ratio, and the share
  of pixels above 80% coverage.
- **Browser cells:** each glyph was drawn alone at an integer origin in its own cell.
- **SDFs:**
  - single-channel fields built by an anti-aliasing-aware Euclidean distance transform
    ([`sdf.c`](../../spikes/fonts/sdf.c), the TinySDF method: Felzenszwalb's EDT seeded with sub-pixel offsets from
    coverage);
  - stored as R8 at 32 px per em with a 4 px range, the same field density as LUI's MSDF 32/4;
  - decoded with LUI's maths (bilinear, `(sd − 0.5) · range · size / 32 + 0.5`).
- **MSDF line:** LUI fontc 32/4 with the placement fix, built exactly as #97 built it. Its numbers reproduce #97 to
  the digit.

`textRendering = 'geometricPrecision'`, Noto subset (top to bottom per size: stb, `fillText` coverage, SDF from
`fillText` 32 px, SDF from `fillText` 64 px, SDF from stb 64 px, MSDF 32/4):

![Quality at 1×](fonts/quality-1x.png)

The 12 px lines, enlarged four times:

![12 px zoomed](fonts/quality-1x-zoom.png)

At 2×: [full](fonts/quality-2x.png), [12 px @2x zoomed](fonts/quality-2x-zoom.png).

| device px | `fillText` default | `fillText` geometricPrecision | SDF from `fillText` 32 px | SDF from `fillText` 64 px | SDF from stb 64 px (control) | MSDF 32/4 (LUI, fixed) |
|---:|---|---|---|---|---|---|
| 12 | 32.5 / 1.063 / .275 | **10.1** / 0.996 / .197 | 16.2 / 0.997 / .200 | 16.5 / 0.981 / .108 | 16.2 / 0.981 / .098 | 14.5 / 1.002 / .175 |
| 14 | 27.6 / 1.036 / .281 | **10.2** / 1.000 / .234 | 17.1 / 1.000 / .253 | 16.7 / 0.977 / .190 | 16.4 / 0.978 / .179 | 14.8 / 0.998 / .232 |
| 16 | 30.2 / 1.027 / .306 | **10.6** / 0.990 / .269 | 15.1 / 1.005 / .256 | 15.7 / 0.978 / .244 | 15.6 / 0.977 / .242 | 13.5 / 1.006 / .252 |
| 24 (12 @2×) | 14.1 / 0.984 / .451 | **8.2** / 0.988 / .430 | 12.8 / 1.009 / .456 | 11.3 / 0.998 / .449 | 11.1 / 0.996 / .442 | 8.7 / 1.004 / .440 |
| 28 (14 @2×) | 12.0 / 0.983 / .504 | **6.0** / 0.991 / .501 | 11.7 / 1.003 / .514 | 9.8 / 1.001 / .494 | 9.8 / 1.000 / .488 | 7.1 / 1.005 / .496 |
| 32 (16 @2×) | 33.5 / 1.035 / .537 | **6.5** / 0.998 / .534 | 6.6 / 0.999 / .535 | 8.5 / 1.006 / .536 | 7.7 / 1.006 / .538 | 6.7 / 1.008 / .531 |
| 48 (24 @2×) | 13.6 / 0.992 / .658 | **4.4** / 1.000 / .652 | 12.6 / 0.999 / .682 | 10.3 / 0.999 / .661 | 9.8 / 0.999 / .660 | 4.9 / 1.006 / .652 |

Each cell is mean |Δ| vs stb / ink ratio / solid share. For scale: stb against unhinted FreeType was 6.1–7.3 in #3,
and the eye could not tell those apart. The default-rendering SDF columns are in `tables.md`; with default rendering,
the 32 px raster inherits the hinting shift and scores 27–39.

- **Default rendering is hinted on Linux.** At 12, 14, 16 and 32 px, glyphs sit 0.16–0.47 px higher on average and
  carry 3–6% more ink than stb's exact coverage. At 24, 28, 48 and 64 px the shift is under 0.08 px.
  - That is the signature of vertical-only hinting, though the cause was not confirmed in Chrome's source.
  - It looks sharper: solid share 0.275 against 0.230 at 12 px.
  - But it differs per size, so it is a bad source for a size-independent field.
  - `geometricPrecision` turns it off, and the browser then matches stb as closely as FreeType does.
- **A field built from a `fillText` raster is as good as one built from stb's raster.** At 64 px with
  `geometricPrecision` the two differ by 0.1–0.8 in mean |Δ|. The browser is therefore a usable outline-free source
  for distance fields.
- **A single-channel SDF at 32/4 is a little softer than MSDF 32/4 at 12–16 px:** 15.6–16.7 against 13.5–14.8, and a
  solid share of 0.10–0.11 against 0.175 at 12 px. It needs a quarter of the texture memory (R8 against RGBA8), and
  its generator is 0.8 KiB gz of wasm. At 2× both are within 5–10 of stb.
- **System font check.** `system-ui` cells against stb on the file fontconfig returns (DejaVu Sans): 20.9–27.4 at
  12–16 px with default rendering. DejaVu ships bytecode hints, and Chrome applies them. The SDF from the 64 px
  `system-ui` raster was 16.8–18.1. So the browser's system font and the file on disk are the same outlines, drawn
  differently.

### Speed (Chrome 159 worker, median of 8 runs after a first run; AMD Ryzen 9 7950X, a shared machine)

| step | 16 px | 32 px | 64 px |
|---|---:|---:|---:|
| `fillText` + `getImageData`, glyph by glyph (FontFace Noto; µs per glyph) | 8.7–9.5 | 11.3–14.2 | 30.1–33.4 |
| the same for 80 glyphs drawn into one sheet, one `getImageData` (ms per screen) | 0.27–0.40 | 0.58–0.69 | 1.70–2.13 |
| stb in wasm, rasterise (µs per glyph) | 1.9–3.3 | 3.2–5.0 | 3.1–4.9 |
| EDT SDF in wasm (µs per glyph; 64 × 64 tile at factor 1, 108 × 112 at factor 2) | | 87–95 | 233–255 |

- **First run.** The first 80-glyph run costs 2–4 ms with `fillText`, against 0.3–0.6 ms for stb.
- **EDT scratch.** It uses 290 KiB of static floats sized for a 192 × 192 tile. A 112 × 112 cap would need 100 KiB.
- **Host build.** The same EDT, built natively for x86-64, takes 194 µs per 64 px glyph.
- **The EDT was not optimised.** It runs over the whole cell, so restricting it to the band near the outline should
  cut its cost several times.

## Delivery: the owner's option in detail

**Chunks.** These are Noto Sans 2.015 unhinted, `kern`-only, cut by script with fontTools 4.69.1. Each is
self-contained, so kerning pairs across chunks are dropped. Those pairs only matter inside mixed-script words.

| chunk | codepoints | glyphs | TTF raw | TTF gz | **TTF br** | woff2 | trusted pack, br (outlines + metrics + cmap) | pack + GPOS br |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Latin (U+0020–007E, U+00A0–017F, punctuation, €, ™, arrows, −, U+FFFD) | 358 | 370 | 26.1 | 15.3 | **14.0** | 11.6 | 14.3 | 16.0 |
| Cyrillic (U+0400–04FF, ₴, ₽, №) | 259 | 288 | 27.6 | 16.0 | **14.9** | 12.5 | 14.9 | 16.0 |
| Greek (U+0370–03FF) | 121 | 151 | 12.3 | 7.7 | **7.3** | 6.2 | 7.0 | 7.5 |
| Bulgarian only (А–я, Ѐ, Ѝ, ѐ, ѝ, №) | 69 | 75 | 7.4 | 4.8 | **4.5** | 3.7 | 3.9 | 4.4 |
| Latin + Cyrillic, one file | 617 | 639 | 56.1 | 29.3 | **26.8** | 22.3 | 27.4 | 30.0 |
| all three (the #3 subset) | 738 | 760 | 71.9 | 35.0 | **31.8** | 26.7 | 32.5 | 35.6 |

All sizes are in KiB. The public CDNs serve Noto Sans 400 as the same woff2 files: Latin 12.8, Cyrillic 6.9 and
Greek 7.7 KiB from Google, Bunny and Fontsource alike (measured byte counts, 2026-12-18). Their Latin chunk covers
fewer codepoints than ours.

**How to serve them:**
- **URL and caching.** Same origin. Content-hashed URL (`/fonts/noto-sans-400-cyrillic.<sha256-8>.ttf`).
  `Cache-Control: public, max-age=31536000, immutable`, and `Content-Encoding: br`, which the browser decodes, so the
  wasm gets plain TTF bytes.
- **Preloading.** A `<link rel="preload" as="fetch" crossorigin>` per default chunk, or a `fetch()` in the render
  worker started at the same time as the wasm fetch.
- **Chunks on demand.** The chunk list is a few bytes per entry (script, unicode ranges, hash). It is compiled into
  the render binary, so it needs no extra round trip. When a string carries a codepoint that no loaded chunk covers,
  the worker fetches that chunk. Meanwhile it draws the codepoint with `fillText`, or as tofu in replay mode, and
  redraws when the chunk lands.
- **Service worker.** Not needed: the HTTP cache with `immutable` already avoids revalidation. Firefox honours
  `immutable` since 49, and Chrome stopped revalidating subresources on reload in 2017
  ([Facebook](https://engineering.fb.com/2017/01/26/web/this-browser-tweak-saved-60-of-requests-to-facebook/)). Cache
  Storage would add the Safari 7-day expiry and code.
- **No CORS or COEP friction.** A same-origin fetch needs neither.

**Glyph pack instead of TTF.** A JUI-owned binary pack was measured:
- **Contents:** cmap entries, then per glyph its advance, bearing, box, contour ends, on-curve flags and
  delta-encoded points, all as fixed little-endian records. That is the J14 style.
- **Size:** within 3% of the TTF after brotli (27.4 against 26.8 KiB for Latin + Cyrillic). Kerning adds 2.6 KiB as
  raw GPOS. A class-pair table of JUI's own was not built.
- **Why bother:** the client then needs no TrueType parser at all, only stb's rasteriser (`stbtt_Rasterize` takes
  vertices) and an O(1)-checked record reader. That matters for untrusted fonts (next section).
- **One format everywhere.** Server-side conversion folds variable fonts to static instances, cubic CFF/CFF2 to
  quadratics, and drops hinting. The client handles a single outline format on every platform.

## Custom and user-uploaded fonts

An uploaded font is untrusted input. The facts:
- **stb_truetype is not safe on untrusted files.** v1.28 says "NO SECURITY GUARANTEE -- DO NOT USE THIS ON UNTRUSTED
  FONT FILES" ([header](https://raw.githubusercontent.com/nothings/stb/master/stb_truetype.h)). CVE-2022-25514/-25515/-25516
  are heap overflows in its table readers
  ([NVD](https://nvd.nist.gov/vuln/detail/CVE-2022-25516)).
- **Font parsers are a real attack surface.** FreeType CVE-2025-27363 (a variable-font out-of-bounds write) was
  exploited in the wild ([oss-security](https://openwall.com/lists/oss-security/2025/05/06/3)).
- **Browsers sanitise first.** Chromium and Firefox pass every web font through the OpenType Sanitizer, OTS
  (BSD-3, C++, [repository](https://github.com/khaledhosny/ots)). Chrome additionally replaced FreeType with the
  Rust Skrifa for web fonts in 133 ([Chrome blog](https://developer.chrome.com/blog/memory-safety-fonts)).

**Recommendation.** Convert at upload time, on the server, in a sandboxed job.
1. Run OTS (sanitise and re-serialise).
2. Use fontTools to instance variable fonts to the theme's weights, convert cubic to quadratic, subset to the chunk
   ranges and drop hinting.
3. Emit the JUI pack, stored under its content hash.

Clients then receive only packs they can check in O(1) per record, as J14 does for every other record. **Not
recommended:** parsing uploads in the protocol worker. That keeps the untrusted parser on every client, and every
client (wasm, Android, Linux) would need the same hardening.

**Licences of uploaded fonts (facts, not advice):**
- **`fsType`.** The OS/2 `fsType` field declares embedding rights: 0 installable, 0x0002 restricted, 0x0004 preview
  and print, 0x0008 editable, 0x0100 no subsetting, 0x0200 bitmap only
  ([OpenType spec](https://learn.microsoft.com/en-us/typography/opentype/spec/os2#fstype)).
- **The bits are advisory on the web.** The WOFF2 spec does not mention them, and the font's EULA governs.
- **SIL OFL 1.1.** It allows web use and embedding of subsets. It treats subsetting for the web as modification,
  which interacts with Reserved Font Names ([OFL FAQ 2.6, 2.7](https://openfontlicense.org/ofl-faq/)).
- **Commercial fonts.** Web licences often meter page views. Their terms were not checked.
- **A practical rule.** Refuse uploads with the 0x0002 or 0x0100 bits. Show the `fsType` and licence name fields to
  the uploader, and keep the original name table in the pack's metadata.

## GDPR and CDN fonts (facts and rulings, no advice)

- **LG München I, 3 O 17493/20, 20 January 2022.**
  - Embedding Google Fonts dynamically sent the visitor's IP address to Google without consent.
  - The court saw no legitimate interest, because the fonts can be self-hosted.
  - It granted an injunction and €100 under Art. 82 GDPR
    ([judgment](https://www.gesetze-bayern.de/Content/Document/Y-300-Z-GRURRS-B-2022-N-612)).
- **The warning-letter wave and the pushback.**
  - Mass warning letters followed in 2022.
  - On 2022-12-21 prosecutors searched the senders' premises over about 2,418 suspected cases of attempted fraud and
    extortion ([ComputerBase](https://www.computerbase.de/2022-12/abmahnwelle-google-fonts-bundesweite-durchsuchungen-und-346-000-euro-sichergestellt/)).
  - Courts then found automated claims abusive: AG Ludwigsburg 8 C 1361/22 and LG München I 4 O 13063/22 (2023)
    ([summary](https://ohn.haendlerbund.de/recht/urteile-entscheidungen/137928-google-fonts-abmahnungen-missbraeuchlich)).
- **Pending at the Court of Justice: C-654/25**, referred by the BGH (VI ZR 258/24, 28 August 2025)
  ([curia](https://curia.europa.eu/site/jcms/p1_1000070156/de/bundesgerichtshof-beschluss-vom-28-august-2025-vi-zr-258/24)).
  - The Advocate General's opinion is reported, from secondary sources, as delivered on 5 November 2026
    ([Hunton](https://www.hunton.com/privacy-and-cybersecurity-law-blog/advocate-general-issues-opinion-on-dynamic-ip-addresses-and-gdpr-compensation-claims)).
  - The judgment is pending.
- **CJEU C-300/21 (4 May 2023).** A GDPR breach alone does not create a right to damages, but no seriousness threshold
  may be required ([curia](https://curia.europa.eu/jcms/jcms/p1_3952019/en)).
- **The EU–US Data Privacy Framework is in force.** The General Court dismissed Latombe (T-553/23) on 3 September
  2025, and the appeal C-703/25 P is pending
  ([IAPP](https://iapp.org/news/a/european-general-court-dismisses-latombe-challenge-upholds-eu-us-data-privacy-framework)).
- **Regulators.** No statement by the Bulgarian CPDP (КЗЛД) on web fonts was found.
- **Bunny Fonts.** It is an EU (Slovenian) company that claims zero logging
  ([bunny.net/gdpr](https://bunny.net/gdpr/)). Its edge server still receives the IP address. The test request was
  answered by an edge labelled `BunnyCDN-BG1`.
- **Same-origin chunks avoid the question.** No third party receives the request.

## Android

**API** (all API 29, J10's minimum; [NDK font reference](https://developer.android.com/ndk/reference/group/font)):
- **Headers.** `ASystemFontIterator_open/next` (`android/system_fonts.h`); the `AFont_get*` getters
  (`android/font.h`): file path, collection index, axes, weight, italic and locale; and
  `AFontMatcher_create/setStyle/setLocales/match` (`android/font_matcher.h`).
- **`AFontMatcher_match`** takes a family name and UTF-16 text. It returns the font for the longest run it can draw,
  plus the run length, so it is also the fallback-chain walker.
- **File access.** The documentation guarantees the returned file can be opened `O_RDONLY`. Updatable fonts under
  `/data/fonts` are world-readable by design
  ([AOSP](https://source.android.com/docs/core/fonts/custom-font-fallback)).
- **No fonts.xml.** Current AOSP marks it deprecated in favour of the iterator, so JUI should not parse it.

**What ships** (AOSP, verified per release branch by the research for this ticket; the stb results are measured here
on AOSP's own files):

| font | Android | format | stb_truetype 1.28, measured |
|---|---|---|---|
| `Roboto-Regular.ttf` (default `sans-serif`) | 12+ | one **variable** glyf file: wght 100–900 (default 400), wdth 75–100, ital 0–1 | opens; draws the **default instance only** (Regular, upright). Medium, Bold and Italic need `gvar`/`avar`, which stb lacks |
| `RobotoStatic-Regular.ttf` | 12+ | static glyf, Roboto 2.138 | opens; Regular only, and fonts.xml does not reference it |
| Roboto Flex | 15+ | variable glyf, 13 axes | default instance only (by format; not measured) |
| Noto Sans per script (`.ttf`, many `.otf` CFF) | all | glyf or CFF | both open (CFF measured on an installed Fira font) |
| `NotoSansCJK-Regular.ttc` | 12–14 | OTF collection with `CFF ` | opens (TTC is supported) |
| `NotoSansCJK-wght-400-900.otf.ttc` | 16+ (15 behind a flag) | **CFF2** variable | **fails**: `stbtt_InitFont` needs `glyf` or `CFF `. Measured with Debian's CFF2 Cantarell |
| `NotoColorEmoji.ttf` | 13+ | COLRv1; Android 17 QPR1 adds a bitmap "3D" option | no colour support |
| OEM fonts (SamsungOne, Pixel's Google Sans) | vendor | not verified | `AFontMatcher` returns them |

- **Weights for Material.** Material 3's labels and titles use weight 500. With only system Roboto and stb, Android
  would draw them as 400. Either add `gvar`/`avar` interpolation, or fetch static Regular and Medium chunks; the second
  is recommended.
- **CJK.** On Android 16+ CJK needs a CFF2 path that stb does not have. That is out of scope for J4 (Latin, Cyrillic,
  Greek).
- **Emoji.** COLR and bitmap colour fonts do not fit coverage or MSDF atlases. Options, in order:
  1. no emoji in 0.1;
  2. a separate RGBA atlas page filled by the platform's own rasteriser: `fillText` on the web, and on Android the
     Java view's `Canvas` → `Bitmap`, read through `AndroidBitmap_lockPixels`;
  3. Noto Emoji, the monochrome outline font, as a pack, which works with stb, SDF and MSDF on every platform.

## Linux

**This box: Ubuntu 26.04, fontconfig 2.17.1, minimal fonts.**
- **`fc-match`.** It returns DejaVu Sans for `sans-serif`, for `:lang=bg`, `:lang=el` and `:lang=ja` (no CJK font is
  installed), and for `emoji` (no emoji font is installed).
- **Installed faces.** 44 TrueType and 97 CFF (Fira), all static.
- **fontconfig cost** ([`fc_time.c`](../../spikes/fonts/fc_time.c)): `FcInitLoadConfigAndFonts` takes 2.4 ms with a
  warm cache, one `FcFontMatch` takes 96 µs, and the process grows by 1.6 MiB RSS. That heap belongs to fontconfig,
  not to JUI, so it falls outside J1's library-owned 1 MiB. It is still worth recording.
- **`dlopen` fontconfig rather than link it.** JUI stays loadable on minimal systems without it. The alternative is
  walking `/usr/share/fonts`, `/usr/local/share/fonts` and `~/.local/share/fonts` and reading name tables ourselves.
  That reimplements fontconfig's family matching and its distribution configuration (`60-latin.conf` prefers Noto
  Sans, then DejaVu Sans), so it is not worth it.

**Defaults on common distributions** (research for this ticket, sources in the ticket):

| distribution | default sans for fontconfig | format | stb |
|---|---|---|---|
| Ubuntu desktop (Recommends installed) | Noto Sans (fonts-noto-core); the GNOME UI font is Ubuntu Sans (variable) | static glyf; Ubuntu Sans variable glyf | opens; Ubuntu Sans at its default instance |
| Ubuntu minimal / this box | DejaVu Sans | static glyf | opens (measured) |
| Fedora 36+ | Noto Sans, variable packages since 36; GNOME 48 (Fedora 42) UI font Adwaita Sans | variable glyf | opens; **Adwaita Sans measured: default instance wght 400, opsz 14** |
| Debian 13 GNOME | `gnome-core` depends on Cantarell; Noto Sans static; DejaVu | Cantarell is **CFF2** variable | **Cantarell fails (measured)**; fontconfig must be asked for a fallback face that stb can open |
| Arch | none by default; packages depend on the virtual `ttf-font` | depends | depends |

The rule for Linux and Android alike: ask the platform for a face, open it with stb, and when `stbtt_InitFont` fails
(CFF2) or the face is variable and a non-default weight is needed, move to the next face. Fetched packs sit before
all of this in the order.

## Apple (later)

`CTFontCreatePathForGlyph` returns a `CGPath` whose elements (`CGPathApply`: move, line, quadratic, cubic) can feed
JUI's rasteriser or MSDF generator directly. No font file is needed, which matters because SF's files are not meant to
be opened by apps. Apple Color Emoji (sbix) returns no path and needs `CTFontDrawGlyphs` into a bitmap. This is
feasible on paper and was not tried.

## Determinism and replay

What differs across devices when text comes from the platform:
- the face itself (Roboto variants, SamsungOne, DejaVu or Noto, Liberation behind `Arial`);
- its version;
- hinting (measured here: 0.16–0.47 px vertical shifts at some sizes with Chrome's default rendering);
- the fallback face per script;
- the browser's rasteriser and gamma.

Any of these changes advances, and so line breaks, layout and the screen digest. Rules:

1. **The log header lists every face the run used**, one record each:
   - its source: `pack`, `system-file` or `browser`;
   - the SHA-256 of the pack or file bytes;
   - family and version, from name IDs 1 and 5;
   - the collection index;
   - variation coordinates;
   - the chunk id.

   For `browser` faces there are no bytes. Record the user-agent string, the CSS family string,
   `textRendering`, and an **advance fingerprint**: the widths of a fixed probe string at 64 px. On this box,
   "Hamburgefonstiv Жълтата 0123" measured 925.125 px for `sans-serif` and 1064.031 px for `system-ui`.
2. **The header also holds the rasteriser and atlas parameters:** build hash, mode (coverage, SDF or MSDF), field size
   and range, and device pixel ratio.
3. **Replay is exact only if every face is a `pack` or `system-file` whose hash matches.** Otherwise replay reports a
   font divergence. It then substitutes the pinned pack and compares state, not glyph positions. That fits the plan:
   the action digest covers what the user saw, and the divergence report names the face.
4. **Goldens and CI use only the pinned packs** (the Noto Sans 2.015 subset chunks of this document), stb coverage
   and the CPU path. They never use system fonts or `fillText`. CI machines have no fonts in the picture at all.
5. **Simple's till and back office run in `pack` mode by default.** `fillText` and system faces appear only for
   codepoints the packs lack, and they are logged.

## Theme fit: what "system font" means per platform

- **Ant Design's `fontFamily` token** is the system stack: `-apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto,
  'Helvetica Neue', Arial, 'Noto Sans', sans-serif, …`
  ([seed.ts](https://raw.githubusercontent.com/ant-design/ant-design/master/components/theme/themes/seed.ts)). In
  Chrome on this Linux box the whole stack measured as Liberation Sans, the face behind Arial.
- **Material 3's typeface tokens** are `Roboto` for both brand and plain
  ([material-web tokens v0.192](https://raw.githubusercontent.com/material-components/material-web/main/tokens/versions/v0_192/_md-ref-typeface.scss)).

JUI's theme should carry a typeface token with two kinds of value:

| token value | web | Android | Linux |
|---|---|---|---|
| `pack:<family>` (default for both themes; Ant → Noto Sans or Inter, Material → Roboto) | fetched chunks | fetched chunks, disk cache | fetched chunks, disk cache |
| `system` | `fillText` with `system-ui` (not replayable) | `AFontMatcher("sans-serif")` → Roboto or the OEM face | fontconfig `sans-serif` |

Ant's stack cannot be honoured literally outside a browser. Its intent is "the platform's UI face", which is
`system`.

## What this means for other tickets

- **J5 (web text).** The decision to ship a subset font stands, but **the font travels as separate, same-origin,
  content-hashed chunks, not inside the wasm.** The 150 KiB gz wasm budget then holds only stb, about 9 KiB.
  `fillText` is added as the fallback for uncovered codepoints.
- **#18 (Text, 0.1).**
  - The atlas takes glyphs from a *glyph source* interface. 0.1 implements two sources:
    - **packs or chunk files**, through stb;
    - **`fillText` cells** in the web render worker, using `geometricPrecision`, a `FontFace` loaded in the worker,
      and a codepoint-keyed cache.
  - Kerning comes from GPOS through stb. For `fillText` it is a pair cache built with `measureText`; exactness was
    verified here.
  - Graphemes come from `Intl.Segmenter` on the web and JUI's table elsewhere. Line breaks always come from JUI's own
    table.
  - Goldens use the pinned chunks only.
  - Add the log-header face records above.
- **#99 (MSDF on the client).**
  - Its input should be quadratic outlines from the pack, or stb's outlines (including CFF cubics) for system files.
    MSDF cannot be built from `fillText`; only a single-channel SDF can.
  - Its benchmark should include the EDT SDF measured here as the baseline:
    - quality: 15.6–16.7 at 12–16 px against 13.5–14.8 for MSDF;
    - cost: 233 µs per glyph in wasm, unoptimised, against 650–900 µs native for LUI fontc;
    - size: 0.8 KiB gz;
    - texture: a quarter of the memory.
  - If #99's MSDF is not clearly sharper than that at 12–16 px, the single-channel SDF is the cheaper default.
- **New ticket suggested: the trusted glyph-pack converter.** It runs server-side: OTS, then fontTools instancer,
  cu2qu and subset, then pack records. It also needs a chunk manifest compiled into the render binary. It serves
  custom fonts and uploads, Material's Medium weight, and CFF2 faces.
- **J10 (Android 29) holds.** The system-font API exists from 29, but it is the fallback, not the primary source.

## Open questions for the owner

1. Is `pack` mode the default for Simple, with `fillText` and system faces only as logged fallbacks? This
   recommendation assumes yes, because replay needs it.
2. Which pack family per theme: Noto Sans (as measured) or Inter for Ant, Roboto for Material? Each adds about
   27 KiB br per weight for Latin + Cyrillic.
3. Should users be able to upload fonts in 0.x? If so, the server needs the converter job: OTS plus fontTools, which
   is Python and C++, in a sandbox. The plan has no server-side font tooling yet.
4. Is a `system` typeface token wanted at all? It gives up replay, but it is what Ant's stack means.
5. Emoji: none in 0.1, then a platform-drawn RGBA page or monochrome Noto Emoji outlines?
6. Both Safari and Firefox need a device run of `fillText` in a worker before the fallback relies on them. Open
   bugs: Firefox [2093579](https://bugzilla.mozilla.org/show_bug.cgi?id=2093579) (a thread-safety assertion on
   Windows) and [2020917](https://bugzilla.mozilla.org/show_bug.cgi?id=2020917) (`system-ui` differs from the DOM on
   macOS); WebKit [225201](https://bugs.webkit.org/show_bug.cgi?id=225201).

## What was not measured

- **Only Chrome was run.** No Firefox, Safari, phone or Android device was available. Their columns come from MDN
  browser-compat-data, bug trackers and standards positions, read on 2026-12-18.
- **The phone CPU figures are ×4 of the desktop**, which is an assumption. Bulgarian latency was not found in any
  source that could be read.
- **#99 has not landed.** The MSDF cost is LUI fontc's, native and single-threaded (0.48–0.67 s for 738 glyphs over
  two runs), not a C generator in wasm.
- **Android was not run.** Its findings come from AOSP's own Roboto files, opened with stb here, and from AOSP
  sources. `AFontMatcher` was not called on a device.
- **Not built:**
  - a pack reader;
  - a class-kerning table of JUI's own (GPOS is counted raw);
  - a Brotli decoder for wasm (its size is quoted from the format: the static dictionary alone is 122,784 bytes,
    RFC 7932).
- **The `fillText` glue** in production is estimated at about 1 KiB. The spike's `worker.js` holds measurement code
  as well.
- **The EDT was not optimised.**
- **Legal facts are as reported by the linked sources.** Several are secondary, as marked.

## Reproduce

The study code was removed from the tree; it stays in the history at commit `749582003`.

```sh
JUI_FONTS_CACHE=/some/empty/dir LUI_ROOT=/path/to/simple-business/lui JUI_FONTS_CDN=1 spikes/fonts/run.sh
```

`LUI_ROOT` (private, read only) adds the MSDF reference, and `JUI_FONTS_CDN=1` adds the CDN probe. Both are optional.

The script does the following:
1. Fetches the pinned sources and checks their hashes:
   - stb at `21866938`;
   - Noto Sans 2.015 unhinted;
   - AOSP `external/roboto-fonts` at `5d982bb4` (Roboto variable and RobotoStatic);
   - GNOME `adwaita-fonts` at `301f8351`;
   - Debian `fonts-cantarell_0.303.1-4`.
2. Builds a venv (fontTools 4.69.1, brotli 1.2.1, Pillow 12.0.0) and cuts the chunks.
3. Builds:
   - the wasm module (stb + EDT, freestanding, no imports);
   - the host programs `quality`, `probe` and `fc_time`.
4. Asks fontconfig for faces and probes every face with fontTools and stb.
5. Runs Chrome headless with the GPU off and a throwaway profile in the cache.
6. Optionally builds LUI fontc's MSDF as #97 did.
7. Compares, then writes `out/results.json` and `out/tables.md` in the cache and the PNGs into `docs/spikes/fonts/`.

A run takes about 15 s once the sources are fetched and LUI fontc is built. Sizes and images are byte-identical between runs; times vary by
±30% on this shared machine.
