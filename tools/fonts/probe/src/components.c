#include <string.h>

#include "icons/icons.h"
#include "internal.h"
#include "render/paint/paint.h"
#include "render/raster/raster.h"
#include "tools/fonts/chunks/icons_material.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "tools/fonts/chunks/noto_semibold_latin.h"

enum {
    atlas_side = 512,
    instance_capacity = 1024,
    face_count = 4,
    sheet_width = 360,
    sheet_height = 320,
    round_limit = 128,
    glyphs_per_round = 16,
    hover = sdk_variant_hover << sdk_variant_shift,
    pressed = sdk_variant_pressed << sdk_variant_shift,
    focused = sdk_variant_focused << sdk_variant_shift,
    disabled = sdk_variant_disabled << sdk_variant_shift,
    tile_log_capacity = 262144,
    tile_header_bytes = 16,
    sheet_size_shift = 16
};

static uint8_t atlas_texels[atlas_side * atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct font_face faces[face_count];
static struct text_font regular;
static struct text_font strong;
static struct text_font symbols;
static struct render_instance storage[instance_capacity];
static struct render_list list;
static JuiFrame frame;

static void add(uint32_t kind, uint32_t point, uint32_t size, uint32_t style) {
    frame.draws[frame.draw_count++] = (JuiDraw){kind, point, size, style, 0, 0, frame.clip_count, 0};
}

static void words(uint32_t point, uint32_t size, uint32_t style, const char *text) {
    uint32_t offset = frame.text_used;
    for (uint32_t index = 0; text[index] != 0; index++) {
        frame.text[frame.text_used++] = (uint8_t)text[index];
    }
    add(jui_draw_text, point, size, style);
    frame.draws[frame.draw_count - 1].text_offset = offset;
    frame.draws[frame.draw_count - 1].text_length = frame.text_used - offset;
}

static void controls(void) {
    static const uint32_t buttons[] = {sdk_box_button, sdk_box_button | hover, sdk_box_button | pressed, sdk_box_button | disabled,
                                       sdk_box_button_primary, sdk_box_button_primary | hover, sdk_box_button_primary | pressed,
                                       sdk_box_button_borderless | hover};
    for (uint32_t index = 0; index < sizeof buttons / sizeof buttons[0]; index++) {
        uint32_t left = 16 + (index % 4) * 82;
        uint32_t top = 96 + (index / 4) * 40;
        add(jui_draw_rect, sdk_point(left, top), sdk_size(74, 32), buttons[index]);
        words(sdk_point(left + 15, top + 5), sdk_size(44, 22), index >= 4 && index < 7 ? sdk_style_inverse : sdk_style_body, "Pay");
    }
}

static void fields(void) {
    add(jui_draw_rect, sdk_point(16, 180), sdk_size(150, 32), sdk_box_field | focused);
    add(jui_draw_rect, sdk_point(14, 178), sdk_size(154, 36), sdk_box_focus_ring);
    add(jui_draw_rect, sdk_point(27, 185), sdk_size(40, 22), sdk_box_selection);
    words(sdk_point(27, 185), sdk_size(120, 22), sdk_style_body, "Note 42");
    add(jui_draw_rect, sdk_point(84, 185), sdk_size(1, 22), sdk_box_caret);
    add(jui_draw_rect, sdk_point(180, 180), sdk_size(164, 32), sdk_box_field | hover);
    words(sdk_point(191, 185), sdk_size(140, 22), sdk_style_placeholder, "Search");
    add(jui_draw_rect, sdk_point(16, 228), sdk_size(16, 16), sdk_box_check_off);
    words(sdk_point(40, 225), sdk_size(60, 22), sdk_style_body, "Agree");
    add(jui_draw_rect, sdk_point(108, 228), sdk_size(16, 16), sdk_box_check_on);
    add(jui_draw_icon, sdk_point(108, 228), sdk_size(16, 16), 8u << sdk_pack_shift | sdk_style_inverse);
    words(sdk_point(132, 225), sdk_size(60, 22), sdk_style_link, "Terms");
    add(jui_draw_rect, sdk_point(200, 228), sdk_size(140, 16), sdk_box_placeholder);
}

static void icons_and_list(void) {
    for (uint32_t icon = 0; icon < 16; icon++) {
        add(jui_draw_icon, sdk_point(16 + icon * 20, 256), sdk_size(16, 16), icon << sdk_pack_shift | sdk_style_body);
    }
    add(jui_draw_rect, sdk_point(16, 280), sdk_size(328, 1), sdk_box_divider);
    frame.clips[frame.clip_count++] = (JuiRect){sdk_point(16, 284), sdk_size(328, 24)};
    frame.nodes = 1;
    frame.inner[0] = frame.clip_count;
    words(sdk_point(16, 284), sdk_size(328, 44), sdk_style_body, "Clipped list row one\nrow two below the clip");
}

static void build_frame(void) {
    frame.draw_count = 0;
    frame.text_used = 0;
    frame.clip_count = 0;
    add(jui_draw_rect, sdk_point(0, 0), sdk_size(sheet_width, sheet_height), sdk_box_surface);
    add(jui_draw_rect, sdk_point(8, 8), sdk_size(344, 304), sdk_box_card);
    words(sdk_point(16, 16), sdk_size(328, 22), sdk_style_strong, "Basic components");
    words(sdk_point(16, 40), sdk_size(328, 40), sdk_style_caption, "Text, Button, TextField, CheckBox, Icon, Divider, Card and List "
                                                                  "drawn through render/paint");
    controls();
    fields();
    icons_and_list();
}

static void open_fonts(bool gpu_form) {
    (void)font_open(&faces[0], noto_regular_latin, (uint32_t)noto_regular_latin_len);
    (void)font_open(&faces[1], noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len);
    (void)font_open(&faces[2], noto_semibold_latin, (uint32_t)noto_semibold_latin_len);
    (void)font_open(&faces[3], icons_material, (uint32_t)icons_material_len);
    (void)text_atlas_reset(&atlas, gpu_form ? NULL : atlas_texels, atlas_side);
    regular = (struct text_font){{&faces[0], &faces[1]}, {text_atlas_add_face(&atlas, &faces[0]), text_atlas_add_face(&atlas, &faces[1])}, 2};
    strong = (struct text_font){{&faces[2]}, {text_atlas_add_face(&atlas, &faces[2])}, 1};
    symbols = (struct text_font){{&faces[3]}, {text_atlas_add_face(&atlas, &faces[3])}, 1};
}

static uint32_t paint_sheet(int32_t scale) {
    struct render_surface surface = {(uint32_t)(sheet_width * scale / paint_scale_unit), (uint32_t)(sheet_height * scale / paint_scale_unit),
                                     atlas_side, atlas_side};
    render_list_reset(&list, storage, instance_capacity, &surface);
    struct paint_target target = {{.list = &list, .atlas = &atlas}, {&regular, &strong, &symbols, NULL}, scale, {NULL, 0}};
    return paint_frame(&target, &frame);
}

uint64_t probe_components_digest(int32_t scale) {
    open_fonts(false);
    build_frame();
    uint32_t missing = paint_sheet(scale);
    for (uint32_t round = 0; round < round_limit && missing != 0; round++) {
        (void)text_atlas_step(&atlas, glyphs_per_round);
        text_atlas_next_frame(&atlas);
        missing = paint_sheet(scale);
    }
    struct render_atlas view = text_atlas_view(&atlas);
    return missing != 0 || list.refused != 0 ? 0 : raster_frame_digest(&list, &view);
}

static uint8_t tile_log[tile_log_capacity];
static uint32_t tile_log_used;
static uint8_t sheet_pixels[(size_t)sheet_width * sheet_height * raster_pixel_bytes];

static void log_upload(const struct text_atlas_upload *upload) {
    uint32_t row_bytes = (uint32_t)upload->area.width * text_atlas_texel_bytes;
    uint32_t height = (uint32_t)upload->area.height;
    if (tile_log_used + tile_header_bytes + row_bytes * height > tile_log_capacity) {
        tile_log_used = tile_log_capacity;
        return;
    }
    memcpy(&tile_log[tile_log_used], &upload->area, tile_header_bytes);
    tile_log_used += tile_header_bytes;
    for (uint32_t row = 0; row < height; row++) {
        memcpy(&tile_log[tile_log_used], &upload->texels[(size_t)row * (size_t)upload->stride], row_bytes);
        tile_log_used += row_bytes;
    }
}

static void step_uploads(void) {
    struct text_atlas_upload upload;
    for (uint32_t made = 0; made < glyphs_per_round && text_atlas_step(&atlas, 1) > 0; made++) {
        if (text_atlas_take_upload(&atlas, &upload)) {
            log_upload(&upload);
        }
    }
}

static void raster_sheet(void) {
    struct render_atlas view = text_atlas_view(&atlas);
    struct raster_rows rows = {sheet_pixels, sheet_width, 0, sheet_height};
    raster_rows(&list, &view, &rows);
}

uint32_t probe_sheet(uint32_t gpu_form) {
    open_fonts(gpu_form != 0);
    build_frame();
    tile_log_used = 0;
    uint32_t missing = paint_sheet(paint_scale_unit);
    for (uint32_t round = 0; round < round_limit && missing != 0; round++) {
        if (gpu_form != 0) {
            step_uploads();
        } else {
            (void)text_atlas_step(&atlas, glyphs_per_round);
        }
        text_atlas_next_frame(&atlas);
        missing = paint_sheet(paint_scale_unit);
    }
    if (gpu_form == 0) {
        raster_sheet();
    }
    return missing != 0 || list.refused != 0 || tile_log_used >= tile_log_capacity ? 0 : list.count;
}

const struct render_instance *probe_sheet_instances(void) {
    return storage;
}

const uint8_t *probe_sheet_tiles(void) {
    return tile_log;
}

uint32_t probe_sheet_tile_bytes(void) {
    return tile_log_used;
}

const uint8_t *probe_sheet_pixels(void) {
    return sheet_pixels;
}

uint32_t probe_sheet_size(void) {
    return sheet_width | sheet_height << sheet_size_shift;
}

uint32_t probe_sheet_atlas_side(void) {
    return atlas_side;
}
