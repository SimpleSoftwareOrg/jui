#include "core/host/host.h"
#include "ctest/ctest.h"
#include "render/paint/paint.h"
#include "text/atlas/atlas.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum { capacity = 8, side = 400, page = 512, first_line = 30, unit = paint_scale_unit, tenths = 10, largest_scale = 30, scale_step = 5 };

static const uint8_t party[] = {0xF0, 0x9F, 0x8E, 0x89};

static JuiFrame frame;
static struct text_atlas atlas;
static struct render_instance storage[capacity];
static struct render_list list;
static const struct render_surface surface = {side, side, page, page};

static struct render_area line_of(uint32_t style, int32_t scale) {
    JuiRect rect = {sdk_point(0, first_line), sdk_size(side, jui_host_token(paint_words_of(style)->line))};
    frame.draw_count = 1;
    frame.draws[0] = (JuiDraw){jui_draw_text, rect.point, rect.size, style, 0, sizeof party, 0, 0};
    return paint_area(&rect, scale);
}

static bool inside_its_line(const struct text_font *font, uint32_t style, int32_t scale) {
    struct render_area line = line_of(style, scale);
    render_list_reset(&list, storage, capacity, &surface);
    struct paint_target target = {{.list = &list, .atlas = &atlas}, {font, font, NULL, font}, scale, {NULL, 0}, 0, 0, 0, false};
    paint_frame(&target, &frame);
    float top = (float)line.top / (float)render_subpixels;
    float bottom = (float)(line.top + line.height) / (float)render_subpixels;
    const float *sign = storage[0].rect;
    return list.count == 1 && sign[1] >= top && sign[1] + sign[3] <= bottom;
}

static void check_styles(ctest_t *test, uint32_t theme, const struct text_font *font) {
    CHECK(test, jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    for (uint32_t style = 0; style < sdk_style_count; style++) {
        for (int32_t scale = tenths; scale <= largest_scale; scale += scale_step) {
            CHECK_EQ_U64(test, inside_its_line(font, style, scale * unit / tenths) ? style : sdk_style_count, style);
        }
    }
}

static void a_sign_stays_inside_its_line(ctest_t *test) {
    struct font_face noto;
    struct font_face roboto;
    CHECK(test, font_open(&noto, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    CHECK(test, font_open(&roboto, roboto_regular_latin, (uint32_t)roboto_regular_latin_len));
    CHECK(test, text_atlas_reset(&atlas, NULL, page));
    atlas.sign_source = true;
    atlas.sign_rows = true;
    frame.text_used = sizeof party;
    for (uint32_t index = 0; index < sizeof party; index++) {
        frame.text[index] = party[index];
    }
    check_styles(test, JUI_THEME_ID_MATERIAL, &(struct text_font){{&roboto}, {0}, 1});
    check_styles(test, JUI_THEME_ID_ANT, &(struct text_font){{&noto}, {0}, 1});
}

CTEST_SUITE("emoji", {"a_sign_stays_inside_its_line", a_sign_stays_inside_its_line})
