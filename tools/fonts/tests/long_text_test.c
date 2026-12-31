#include <string.h>

#include "core/host/fonts.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "theme/theme.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum {
    text_room = 4096,
    text_least = 64,
    texts = 80,
    rounds = 6000,
    piece_most = 40,
    widths = 3,
    narrow = 120,
    wide_step = 170,
    atlas_side = 1024,
    page_width = 300,
    page_height = 8000,
    clip_top = 1300,
    clip_height = 200,
    pages = 2,
    paint_text_length = 3000,
    glyphs = 4096,
    mix_second = 5
};

static const char *const words[] = {"a ", "table ", "for ", "twelve, ", "AVATAR ", "маса ", "Поръчка ", "\n", "ТА", "To ", "https://example.org/a-long-path ", "- "};

static uint8_t known[texts][text_room];
static uint32_t lengths[texts];
static uint32_t seed = 7;
static uint8_t texels[atlas_side * atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static JuiFrame frame;
static struct render_instance whole[glyphs];
static struct render_instance part[glyphs];

static uint32_t chance(uint32_t below) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << mix_second;
    return (seed >> 1) % below;
}

static bool add_latin(void) {
    return jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len);
}

static bool add_cyrillic(void) {
    return jui_fonts_add(jui_font_noto_regular + 1, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len);
}

static uint32_t add_words(uint8_t *text, uint32_t length, uint32_t room) {
    for (uint32_t count = 1 + chance(piece_most); count > 0; count--) {
        const char *word = words[chance(sizeof words / sizeof words[0])];
        uint32_t size = (uint32_t)strlen(word);
        if (length + size > room) {
            break;
        }
        memcpy(text + length, word, size);
        length += size;
    }
    return length;
}

static uint32_t point_before(const uint8_t *text, uint32_t byte) {
    while (byte > 0 && (text[byte] & 0xC0) == 0x80) {
        byte--;
    }
    return byte;
}

static void change(uint32_t which) {
    uint8_t *text = known[which];
    uint32_t length = lengths[which];
    uint32_t kind = chance(8);
    if (kind == 0 || length > text_room - text_room / 4) {
        length = 0;
    }
    if (kind == 1 && length > 0) {
        length = point_before(text, chance(length));
    }
    if (kind == 2 && length > 0) {
        uint32_t near = length > text_least ? length - chance(text_least) : 0;
        length = point_before(text, near < length ? near : length - 1);
    }
    if (kind == 3 && length > 0) {
        text[0] = text[0] == 'W' ? 'i' : 'W';
        for (uint32_t i = 1; i < length && (text[i] & 0xC0) == 0x80; i++) {
            text[i] = 'x';
        }
    }
    lengths[which] = add_words(text, length, text_room);
}

static SdkSize measured_as(JuiBytes text, uint32_t width, uint32_t size, uint32_t height) {
    struct text_style style = {jui_fonts_current().regular, (int32_t)jui_host_token(size) * render_subpixels, {0, 0, 0, 0}};
    struct text_span span = {text.bytes, text.length};
    struct text_line line = {0, 0, 0};
    int32_t widest = 0;
    uint32_t count = 0;
    do {
        line = text_next_line(&style, span, line.end, (int32_t)width * render_subpixels);
        widest = line.width > widest ? line.width : widest;
        count++;
    } while (line.end < span.length);
    return sdk_size(((uint32_t)widest + render_subpixels - 1) / render_subpixels, count * jui_host_token(height));
}

static SdkSize measured_whole(JuiBytes text, uint32_t width) {
    return measured_as(text, width, sdk_token_font_size_body, sdk_token_line_height_body);
}

static uint32_t wrong_sizes(uint32_t which) {
    JuiBytes text = {known[which], lengths[which]};
    uint32_t width = narrow + wide_step * chance(widths);
    return text.length > 0 && jui_host_text_size(text, sdk_style_body, width) != measured_whole(text, width) ? 1 : 0;
}

static void a_text_that_changes_has_the_size_of_a_new_text(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK(test, add_latin() && add_cyrillic());
    uint32_t wrong = 0;
    for (uint32_t round = 0; round < rounds; round++) {
        uint32_t which = chance(texts);
        change(which);
        wrong += wrong_sizes(which);
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void a_font_that_comes_later_measures_every_text_again(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK(test, add_latin());
    lengths[0] = 0;
    while (lengths[0] < paint_text_length) {
        lengths[0] = add_words(known[0], lengths[0], text_room);
    }
    JuiBytes text = {known[0], lengths[0]};
    SdkSize before = jui_host_text_size(text, sdk_style_body, narrow);
    CHECK_EQ_U64(test, before, measured_whole(text, narrow));
    CHECK(test, add_cyrillic());
    SdkSize after = jui_host_text_size(text, sdk_style_body, narrow);
    CHECK_EQ_U64(test, after, measured_whole(text, narrow));
    CHECK(test, after != before);
}

static void check_styles(ctest_t *test, JuiBytes text) {
    for (uint32_t width = narrow; width <= narrow + wide_step; width += wide_step) {
        CHECK_EQ_U64(test, jui_host_text_size(text, sdk_style_body, width), measured_whole(text, width));
        CHECK_EQ_U64(test, jui_host_text_size(text, sdk_style_caption, width),
                     measured_as(text, width, sdk_token_font_size_caption, sdk_token_line_height_caption));
    }
}

static void a_size_belongs_to_its_style_its_width_and_the_text_size(ctest_t *test) {
    static const char table[] = "A table for twelve, please, at the window";
    static const uint32_t scales[] = {100, 200, 100};
    JuiBytes text = {(const uint8_t *)table, sizeof table - 1};
    jui_fonts_reset(NULL);
    CHECK(test, add_latin());
    for (uint32_t i = 0; i < sizeof scales / sizeof scales[0]; i++) {
        CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scales[i]));
        check_styles(test, text);
        text.length -= 1;
        check_styles(test, text);
        text.length += 1;
    }
}

static uint32_t painted(struct render_instance *storage, uint32_t clip, int32_t scale) {
    static struct render_list list;
    const struct render_surface surface = {page_width * pages, page_height * pages, atlas_side, atlas_side};
    render_list_reset(&list, storage, glyphs, &surface);
    struct paint_target target = {{.list = &list, .atlas = &atlas}, jui_fonts_current(), scale, {NULL, 0}, 0, 0, 0, false};
    frame.draws[0].clip = clip;
    (void)paint_frame(&target, &frame);
    return list.refused == 0 ? list.count : 0;
}

static void add_long_text(void) {
    uint32_t length = 0;
    while (length < paint_text_length) {
        length = add_words(frame.text, length, paint_text_length + piece_most);
    }
    JuiBytes text = {frame.text, length};
    SdkSize size = jui_host_text_size(text, sdk_style_body, page_width);
    frame.text_used = length;
    frame.draw_count = 1;
    frame.draws[0] = (JuiDraw){jui_draw_text, sdk_point(0, 0), sdk_size(page_width, sdk_height(size)), sdk_style_body, 0, length, 0, 0};
    frame.nodes = 1;
    frame.inner[0] = 1;
    frame.clip_count = 1;
    frame.clips[0] = (JuiRect){sdk_point(0, clip_top), sdk_size(page_width, clip_height)};
}

static bool seen(const struct render_instance *glyph, int32_t scale) {
    float top = glyph->rect[1];
    float first = (float)(clip_top * scale / paint_scale_unit);
    float last = (float)((clip_top + clip_height) * scale / paint_scale_unit);
    return top < last && top + glyph->rect[3] > first;
}

static void check_visible(ctest_t *test, int32_t scale) {
    uint32_t all = painted(whole, 0, scale);
    uint32_t some = painted(part, 1, scale);
    uint32_t next = 0;
    uint32_t found = 0;
    uint32_t wanted = 0;
    for (uint32_t i = 0; i < all; i++) {
        bool visible = seen(&whole[i], scale);
        bool same = next < some && memcmp(whole[i].rect, part[next].rect, sizeof part[next].rect) == 0;
        wanted += visible ? 1 : 0;
        found += visible && same ? 1 : 0;
        next += same ? 1 : 0;
    }
    CHECK(test, wanted > text_least);
    CHECK_EQ_U64(test, found, wanted);
    CHECK_EQ_U64(test, next, some);
    CHECK(test, some * 4 < all);
}

static void a_clipped_text_paints_every_letter_that_is_seen_and_few_others(ctest_t *test) {
    CHECK(test, text_atlas_reset(&atlas, texels, atlas_side));
    jui_fonts_reset(&atlas);
    CHECK(test, add_latin() && add_cyrillic());
    add_long_text();
    (void)painted(whole, 0, paint_scale_unit);
    (void)painted(whole, 0, paint_scale_unit * pages);
    struct text_atlas_upload upload;
    while (text_atlas_step(&atlas, glyphs) > 0) {
        (void)text_atlas_take_upload(&atlas, &upload);
    }
    check_visible(test, paint_scale_unit);
    check_visible(test, paint_scale_unit * pages);
}

CTEST_SUITE("long_text",
            { "a_text_that_changes_has_the_size_of_a_new_text", a_text_that_changes_has_the_size_of_a_new_text },
            { "a_size_belongs_to_its_style_its_width_and_the_text_size", a_size_belongs_to_its_style_its_width_and_the_text_size },
            { "a_font_that_comes_later_measures_every_text_again", a_font_that_comes_later_measures_every_text_again },
            { "a_clipped_text_paints_every_letter_that_is_seen_and_few_others", a_clipped_text_paints_every_letter_that_is_seen_and_few_others })
