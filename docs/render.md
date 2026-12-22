# Render primitives

*render lane · the display list beyond boxes, shadows, glyphs and images*

Every primitive is one or more 88-byte instances of the same quad pipeline (`render/render.h`), shaded the same way by `quad.wgsl`
(WebGPU, and Vulkan through naga's `quad.spv`) and by `render/shade` for the CPU rasteriser. Positions are subpixels (64 per pixel) and
move with `render_list_shift`; every instance takes the clip that is current when it is added.

| Call | Instances | Notes |
|---|---|---|
| `render_list_stroke(list, path, style)` | one `segment` (kind 4) per edge | `width`, `cap` (butt, round, square), `join` (miter with limit 4, then bevel; round; bevel), `dash`/`gap`/`phase` (0: solid; caps apply to dashes). Joints split the overlap on the bisector exactly, so a translucent stroke is not darker at its corners. Repeated points are skipped |
| `render_list_fill(list, path, paint)` | trapezoids (kind 5) | even-odd, up to `render_fill_points` (32) points, self-crossing allowed. Strips split at every vertex and crossing; only the outermost vertical sides are anti-aliased |
| `render_list_area(list, line, baseline, paint)` | one trapezoid per step | the area between an x-increasing line and a baseline, split where the line crosses it (area charts) |
| `render_list_trapezoid(list, trapezoid, paint)` | one trapezoid | `sides` picks which vertical sides are anti-aliased |
| `render_list_arc(list, style)` | one `arc` (kind 6) | `start` and `sweep` in 1/65536 turn, clockwise on screen from 3 o'clock; `inner` 0 is a sector, else a ring; a full turn is a circle or ring |
| `render_list_scrim(list, colour)` | one box | the whole surface, whatever the shift |
| `render_list_elevation(list, area, radius, level, colour)` | two shadows | ambient (sigma `level`, half the alpha) and key (sigma and drop `level / 2`); the shadow integral is within 0.6/255 of the exact one up to sigma 48 |
| `render_list_push_clip(list, area)`, `render_list_push_layer(list)`, `render_list_pop_clip(list)` | none | a clip stack of `render_clip_depth` (8) levels. `push_clip` narrows; `push_layer` starts an overlay at the whole surface; `render_list_clip` then works inside the top level. Too deep: refused |

`render_list.clear` is the colour a frame starts from (`render_list_reset` sets transparent black). The core sets it to the theme's
surface colour (`sdk_box_surface`) and draws no background box, so no path fills the whole surface twice (#717): the CPU raster fills
its rows with it (premultiplied), Vulkan clears its target to it, and the web passes the same colour with every `draw`.

`struct render_paint` is a solid colour (`render_paint_solid`) or a linear gradient from `from` at `start` to `toward` at `end`.

The scenes `strokes`, `fills`, `arcs` and `overlay` (`render/scenes`) pin list and CPU frame digests; `platform/linux/vulkan/build.sh plain`
draws every scene on lavapipe within 2 of the CPU raster with no validation message.

## Vulkan atlas uploads

`platform/linux/vulkan` (shared by Linux and Android) keeps the atlas only on the GPU. `vulkan_renderer_tile(texels, stride, area)`
stages one tile: `texels` is the tile's first texel (RGBA8), `stride` the bytes between its rows and `area` where it goes in the
atlas. `vulkan_renderer_atlas(atlas, area)` does the same from a CPU atlas. Tiles go through a 32 KiB host-visible staging ring
(`vulkan_staging_bytes`); a tile larger than the ring goes in bands of rows, and when the ring or the 64-copy list is full the
pending copies are submitted at once. The next `vulkan_renderer_draw` records the rest. The first upload clears the atlas on the GPU.

`vulkan_renderer_resize(width, height)` changes the drawn size in place. The target, framebuffer and readback buffer keep the
largest size so far: a size that fits only rewrites the viewport (render area, scissor and readback follow `config`), and a larger
one waits for the device and rebuilds those three at the larger size; the instance, device, pipeline, atlas (with its tiles) and
staging ring stay. Vulkan SC has no `vkFreeMemory`, so there it refuses to grow past the start size: start at the largest size the
window can take. `report.device_bytes` counts every allocation since start, so it grows with each rebuild. `config.hardware` lets
`vulkan_renderer_start` pick a non-CPU device (a phone's GPU); left false, which every Linux caller and every test does, only a CPU
device (lavapipe) is picked. The renderer draws to an offscreen target and reads it back; it has no swapchain yet.
