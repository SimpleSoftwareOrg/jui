# Images

*Ticket #30, render part · plan §5, milestone 0.2*

This page covers how an A2UI `Image` gets from bytes to pixels on the screen. Its decoded pixels live in a fixed pool that the
library never grows. The component and its cache keys belong to the core lane; this page is the render side.

## Decision

1. **One texture page for glyphs and images.** Images use the RGBA8 texture that already holds the glyph atlas, through the same
   binding and sampler. They do not get a texture of their own.
   - `text_atlas_reserve(atlas, rows)` gives the bottom `rows` of the page to images and keeps the rest for glyphs.
   - No driver needs a new binding, pipeline layout or upload path: a driver already uploads areas of the page.
   - The page side is the driver's choice. It must be a power of two from 64 to 2048: 512 on Linux today, 1024 when images are on.
2. **A fixed pool inside the band (`render/images`).**
   - **Shelves:** at most 32. Each shelf is a multiple of 16 rows high and takes slots whose height wastes less than half of it.
   - **Images:** at most 64. Each has a 1-texel gutter, and `images_write` repeats the edge pixels into it, so linear filtering never
     bleeds a neighbour in.
   - **Eviction:** when the band is full, the least recently used shelf that no image drew from in this frame is emptied whole. An
     image used in the current frame is never evicted, so a full pool refuses the newcomer (`images_place` returns NULL). The core
     then draws its placeholder.
   - **Memory:** the pool's own bookkeeping is about 2 KiB. The texels belong to the driver, like the glyph atlas. With the
     atlas in its GPU form (`text_atlas_reset(atlas, NULL, side)`), no CPU copy of the page exists: a driver uploads the decoded
     pixels straight into the slot's area. `images_write` serves the CPU form, which is used by the CPU rasteriser.
3. **Decode at the size shown, never larger.**
   - `images_fit(source, room)` gives the decode target: the size the image is drawn at, times the scale. It keeps the aspect
     ratio, never enlarges, and stays within the band.
   - Every platform decoder below can decode straight to a target size, so a 12-megapixel photo never exists in memory at full
     size. One exception: on the web a fit other than `fill` (below) decodes the source at its full size for a moment, about 48 MB
     for a 12-megapixel photo, to learn that size.
   - One image may take at most the whole band. A larger image is decoded smaller and drawn scaled up by the sampler.
4. **Pixels are premultiplied RGBA8.** That is what linear filtering needs and what every decoder below can produce.
   - The shader's `image_colour` and the CPU rasteriser's `shade` path read the texel as premultiplied colour.
   - They multiply it by the instance's opacity (`fill.a`) and by a rounded-rect coverage (`radii`), so rounded avatars cost
     nothing extra.
5. **Decoders are the platform's.** None is linked into the core.
6. **On the web the page is one `rgba8unorm` texture.** `host_atlas(NULL, side, side)` makes it zeroed. Each glyph tile from
   `text_atlas_take_upload` reaches it as `host_atlas_tile(texels, left | top << 16, width | height << 16)` (op 11, rows packed), one
   `writeTexture` each. Images land in the reserved band of the same texture through `host_atlas_image` (op 12). The `atlas` check in
   `platform/web/tests` draws the probe's components sheet this way in Chrome on SwiftShader and compares it with the CPU raster of the
   same sheet: no channel differs by more than 2.

| platform | decoder | how it reaches the page |
|---|---|---|
| Web | `createImageBitmap(blob, {resizeWidth, resizeHeight, premultiplyAlpha: 'premultiply'})` in the render worker, asked for by `host_atlas_image(url, length, origin, size)`; the worker calls the core's `jui_web_image_ready(origin, size, loaded)` when the pixels are in | `copyExternalImageToTexture` into the slot's area. The CPU copy is skipped. |
| Android | `AImageDecoder` with `setTargetSize` and `ANDROID_BITMAP_FORMAT_RGBA_8888` (premultiplied by default) | decode into the staging rows, then `images_write`, then upload the area it returns |
| Linux | the system's `libpng16`, `libjpeg` (turbo) and `libwebp`, opened at run time like `libxkbcommon`, with scaled decoding where the format has it (JPEG DCT scaling, then a box filter) | `images_write`, then upload the area |

## Fit

`Image.fit` means what CSS `object-fit` means, with the picture centred. An `Image` without `fit` has the catalog's default,
`fill`: the picture is stretched to the box. The core does not know a picture's natural size, so the fit goes to the host with the
request, together with the width of the box in CSS px, and the host draws into the slot with it: `cover` takes the middle part,
`contain` leaves transparent margins, `none` shows one source pixel per CSS px and `scaleDown` the smaller of `none` and
`contain`. The fit is part of the pool's key. For a fit other than `fill` the web host decodes the source once at its natural size
to learn that size, and frees it before the upload. When the pool gives a smaller slot than the box, the picture keeps its place
and size on screen and is less sharp.

## Formats

- **Required:** PNG, JPEG and WebP. These are the formats the A2UI catalogue's examples use and every platform decodes.
- **Not supported:** GIF and APNG show their first frame only. SVG is not an image format here, because icons come from the icon
  font. AVIF is used where the browser has it and is not offered on Linux and Android until there is a need.
- **Limits:**
  - The source may be up to 16,384 × 16,384. Anything larger is refused before decoding.
  - The decode target is at most the band: 1024 × 512 on a 1024 page with half reserved.
  - At most 64 images are resident.

## What the render lane ships (this ticket)

- `render_kind_image` instances and `render_list_image(list, area, {texels, radii, opacity})`.
- The image branch in `render/shaders/quad.wgsl` (and `quad.spv`) and in the CPU rasteriser.
- The scene `images`, drawn on Vulkan (lavapipe) and compared with the CPU rasteriser in CI.
- `render/images`: the pool (`images_place`, `images_find`, `images_next_frame`), `images_fit` and `images_write`.
- `text_atlas_reserve`.

## Left to other lanes

- **Core:** the `Image` component, its key (hash of URL and decode size), the fetch, the placeholder while it decodes or when the
  pool refuses, and a `jui_draw_image` draw kind that paint turns into `render_list_image`.
- **Web:** the atlas texture is `r8unorm` today. Images, and MSDF glyphs, need `rgba8unorm` with the `createImageBitmap` path
  above.
- **Android, Linux drivers:** the decoders in the table, behind the same pool.
