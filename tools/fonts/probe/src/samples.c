#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_greek.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "internal.h"
#include "render/raster/raster.h"

enum {
    atlas_side = 256,
    instance_capacity = 4096,
    line_capacity = 64,
    size_count = 5,
    script_count = 3,
    sample_width = 640,
    sample_height = 720,
    margin = 8,
    pixel = 64,
    round_limit = 256,
    glyphs_per_round = 8,
    shared_sample = 6,
    icons_sample = 7,
    components_sample = 8,
    components_scale = 120
};

const uint64_t probe_samples[probe_sample_count] = {0xcef7410e559ab3a3u, 0x503578afbb53b5b3u, 0x71e4ae1195d0c53cu, 0x9af267a420c4d059u,
                                                    0xf58e96df58d5bda6u, 0x331ac6499ea54a1fu, 0xf58e96df58d5bda6u, 0xcc8d79516768f38du, 0x92b7b3a19420ab4du,
                                                    0x100881a7150905b5u};

static uint8_t atlas_texels[atlas_side * atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct font_face faces[script_count];
static struct text_font font;
static struct render_instance storage[instance_capacity];
static struct render_list list;
static struct text_line line_storage[line_capacity];
static const int32_t sizes[size_count] = {12, 16, 24, 32, 48};
static const struct render_colour ink = {20, 24, 32, 255};

static const char latin[] = "Quick fjord: Ærøskøbing façade, «été» — ½ of €1,234.50; AVATAR Tw";
static const char bulgarian[] = "Ах, чудна българска "
                                "земьо, полей цъфти! Ёж № 5";
static const char greek[] = "Ξεσκεπάζω την ψυχοφθόρα "
                            "βδελυγμία ΆΪώ";
static const char *const texts[script_count] = {latin, bulgarian, greek};

static struct text_span span_of(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    struct text_span span = {(const uint8_t *)text, length};
    return span;
}

static void open_fonts(void) {
    (void)font_open(&faces[0], noto_regular_latin, (uint32_t)noto_regular_latin_len);
    (void)font_open(&faces[1], noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len);
    (void)font_open(&faces[2], noto_regular_greek, (uint32_t)noto_regular_greek_len);
    (void)text_atlas_reset(&atlas, atlas_texels, atlas_side);
    font.count = script_count;
    for (uint32_t index = 0; index < font.count; index++) {
        font.faces[index] = &faces[index];
        font.atlas_faces[index] = text_atlas_add_face(&atlas, &faces[index]);
    }
}

static uint32_t draw_paragraph(struct text_span span, int32_t size, int32_t *top, int32_t scale) {
    struct text_style style = {&font, size * pixel * scale, ink};
    struct text_lines lines = {line_storage, line_capacity, 0};
    (void)text_wrap(&style, span, (sample_width - margin * 2) * pixel * scale, &lines);
    struct text_canvas canvas = {.list = &list, .atlas = &atlas};
    uint32_t missing = 0;
    for (uint32_t index = 0; index < lines.count; index++) {
        struct text_span part = {span.bytes + lines.items[index].start, lines.items[index].end - lines.items[index].start};
        struct text_pen pen = {margin * pixel * scale, *top + text_ascent(&style)};
        missing += text_draw(&canvas, &style, part, pen);
        *top += text_line_height(&style);
    }
    return missing;
}

static uint32_t draw_sample(struct text_span span, int32_t scale) {
    struct render_surface surface = {(uint32_t)(sample_width * scale), (uint32_t)(sample_height * scale), atlas_side, atlas_side};
    render_list_reset(&list, storage, instance_capacity, &surface);
    int32_t top = margin * pixel * scale;
    uint32_t missing = 0;
    for (uint32_t index = 0; index < size_count; index++) {
        missing += draw_paragraph(span, sizes[index], &top, scale);
    }
    return missing;
}

static uint64_t render_text(const char *text, int32_t scale) {
    uint32_t missing = 0;
    for (uint32_t round = 0; round < round_limit; round++) {
        missing = draw_sample(span_of(text), scale);
        if (missing == 0) {
            break;
        }
        (void)text_atlas_step(&atlas, glyphs_per_round);
        text_atlas_next_frame(&atlas);
    }
    struct render_atlas view = text_atlas_view(&atlas);
    return missing != 0 || list.refused != 0 ? 0 : raster_frame_digest(&list, &view);
}

uint64_t probe_sample_digest(uint32_t index) {
    if (index == icons_sample) {
        return probe_icons_digest();
    }
    if (index >= components_sample) {
        return probe_components_digest(components_scale * (int32_t)(index - components_sample + 1));
    }
    open_fonts();
    if (index == shared_sample) {
        render_text(latin, 1);
        render_text(bulgarian, 1);
        uint64_t digest = render_text(greek, 1);
        return atlas.evictions == 0 ? 0 : digest;
    }
    const char *text = texts[index / 2];
    uint64_t digest = render_text(text, 1);
    return index % 2 == 0 ? digest : render_text(text, 2);
}
