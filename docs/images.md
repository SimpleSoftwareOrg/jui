# Images

*Ticket #30, render part · plan §5, milestone 0.2*

This page covers how an A2UI `Image` gets from an address to pixels on the screen. The core keeps a small table of pictures; their
texels belong to the driver.

## Decision

1. **Every picture has a texture of its own (#1156).** Before, all pictures shared a quarter of the glyph page: a phone at scale 2 had
   room for two large ones or six avatars, and none could have more than 126 rows of texels.
   - Memory is what is on the screen: an avatar of 40 px at scale 3 is 56 KiB, a poster of 366 x 458 px at scale 2 is 2.6 MiB.
   - An image instance carries the number of its picture (`render_param_picture`) and reads the whole texture. The number 0 means the
     glyph page.
   - The list of instances stays one list and one command. The driver splits it at the pictures: the instances before, the picture with
     its own texture, the instances after. The shader is the same for both.
   - The price is 2n + 1 draw calls for n pictures. Measured with 24 avatars in Chrome on SwiftShader, 49 calls against 1: no
     difference on WebGPU (0.13 and 0.14 ms in the script), 0.1 ms more in the script on WebGL2.
2. **The core keeps a table of 64 pictures (`core/draw/src/images.c`).** An entry has the key (a hash of the address, the size and the
   fit), the number, the size and the frame it was last in view.
   - **In view first:** the pictures in view are asked for first. After them come those that are laid out but not in view, so that
     they are there when the page is scrolled. Those take only what is free: they never push another picture out.
   - **Budget:** three windows full of texels, at least 4 Mi texels (16 MiB). On a phone of 390 x 844 px that is 16 MiB at scale 2
     and 34 MiB at scale 3.
   - **What goes first:** the picture that is out of view for the longest time. Its number is told to the driver, which frees the
     texture. It is asked for again when it comes back.
   - **In view it stays:** when the pictures in view fill the budget alone, the newcomer keeps its placeholder and is asked for again
     when there is room.
   - **Told once:** the agent then gets the error "At most 27 pictures in a frame; the rest is left out", with the number that have room.
   - A number is never used twice, so an answer that comes too late finds nothing.
3. **Decoded at the size shown, never larger.**
   - The size asked for is the size drawn times the scale, at most 4,096 on the longer side.
   - The driver never makes more texels than the source has. The picture is then drawn larger by the sampler.
   - On the web a file is decoded once at its natural size to learn that size, about 46 MiB for a photo of 12 megapixels, and freed as
     soon as it has the size shown. At most two are decoded at a time.
4. **Pixels are premultiplied RGBA8.** That is what linear filtering needs and what every decoder below can produce.
   - The shader's `image_colour` and the CPU rasteriser's `shade` path read the texel as premultiplied colour.
   - They multiply it by the instance's opacity (`fill.a`) and by a rounded-rect coverage (`radii`), so rounded avatars cost
     nothing extra.
5. **Decoders are the platform's.** None is linked into the core.
6. **On the web** the core sends one command for a picture, `host_picture(url, placed, number, size)` (op 12), and the same command with no
   address to forget it. The worker fetches and decodes the file and calls `jui_web_image_ready(number, loaded)`. What decodes is `js/pictures.js`, which the worker
   loads with the page's first picture, at the same moment as the picture itself (#265). A file that does not come
   is asked for up to five times, as those of the start ([web-driver.md](web-driver.md)), once when it is not there (404). A picture given up
   stays grey until the person comes back to the page (`loaded` 2): then the core asks anew (#1397). The `atlas` check in
   `platform/web/tests` writes a picture and reads its texels back.

| platform | decoder | how it reaches the texture |
|---|---|---|
| Web | `createImageBitmap` in the render worker, twice: at the natural size, then the part and the size that are shown (premultiplied) | `copyExternalImageToTexture`, or `texSubImage2D` on WebGL2 |
| CPU form (the scenario runner) | none: the runner draws a test pattern for `pattern:` addresses | `jui_draw_cpu_pictures(pictures, count)` tells the CPU raster where the texels are |
| Android | not built. `AImageDecoder` with `setTargetSize` and `ANDROID_BITMAP_FORMAT_RGBA_8888` (premultiplied by default) | a texture for each picture |
| Linux | not built. The system's `libpng16`, `libjpeg` (turbo) and `libwebp`, opened at run time like `libxkbcommon`, with scaled decoding where the format has it (JPEG DCT scaling, then a box filter) | a texture for each picture |

## Fit

`Image.fit` means what CSS `object-fit` means, with the picture centred. An `Image` without `fit` has the catalog's default,
`fill`: the picture is stretched to the box. The core does not know a picture's natural size, so the fit goes to the host with the
request, together with the width of the box in CSS px, and the host fills the texture with it: `cover` takes the middle part,
`contain` leaves transparent margins, `none` shows one source pixel per CSS px and `scaleDown` the smaller of `none` and
`contain`. The fit is part of the picture's key.

## Formats

- **Required:** PNG, JPEG and WebP. These are the formats the A2UI catalogue's examples use and every platform decodes.
- **Not supported:** GIF and APNG show their first frame only. SVG is not an image format here, because icons come from the icon
  font. AVIF is used where the browser has it and is not offered on Linux and Android until there is a need.
- **Limits:**
  - The source may be up to 16,384 × 16,384. Anything larger is refused before decoding.
  - A texture has at most 4,096 texels on its longer side.
  - At most 64 pictures are held.
