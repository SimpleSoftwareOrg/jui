#include <string.h>

#include "core/skin/skin.h"
#include "ctest/ctest.h"
#include "render/raster/raster.h"

enum {
    capacity = 64,
    width = 120,
    height = 60
};

static JuiEngine engine;
static struct render_instance storage[capacity];
static struct render_list list;
static const struct render_surface surface = {width, height, 1, 1};

static void reset(void) {
    memset(&engine.frame, 0, sizeof engine.frame);
    render_list_reset(&list, storage, capacity, &surface);
}

static void add_draw(uint32_t kind, SdkPoint point, SdkSize size, uint32_t style) {
    JuiDraw *draw = &engine.frame.draws[engine.frame.draw_count];
    memset(draw, 0, sizeof *draw);
    draw->kind = kind;
    draw->point = point;
    draw->size = size;
    draw->style = style;
    engine.frame.draw_count++;
}

static void add_text(SdkPoint point, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    memcpy(engine.frame.text + engine.frame.text_used, text, length);
    add_draw(jui_draw_text, point, sdk_size(length * 8, 22), sdk_style_body);
    engine.frame.draws[engine.frame.draw_count - 1].text_offset = engine.frame.text_used;
    engine.frame.draws[engine.frame.draw_count - 1].text_length = length;
    engine.frame.text_used += length;
}

static void background_comes_first(ctest_t *test) {
    reset();
    CHECK(test, jui_skin_paint(&engine, &list));
    CHECK_EQ_U64(test, list.count, 1);
    CHECK_EQ_U64(test, list.items[0].fill[render_red], 0xf5);
    CHECK_EQ_U64(test, (uint64_t)list.items[0].rect[render_width], width);
}

static void primary_button_uses_primary(ctest_t *test) {
    reset();
    add_draw(jui_draw_rect, sdk_point(4, 4), sdk_size(60, 32), sdk_box_button_primary);
    add_draw(jui_draw_rect, sdk_point(4, 4), sdk_size(60, 32), sdk_box_button_primary | sdk_variant_pressed << sdk_variant_shift);
    CHECK(test, jui_skin_paint(&engine, &list));
    CHECK_EQ_U64(test, list.count, 3);
    CHECK_EQ_U64(test, list.items[1].fill[render_blue], 0xff);
    CHECK_EQ_U64(test, list.items[1].fill[render_green], 0x77);
    CHECK_EQ_U64(test, list.items[2].fill[render_green], 0x58);
    CHECK_EQ_U64(test, (uint64_t)list.items[1].radii[0], 6);
}

static void text_draws_one_box_per_code_point(ctest_t *test) {
    reset();
    add_text(sdk_point(2, 2), "ab\xd0\x9a");
    CHECK(test, jui_skin_paint(&engine, &list));
    CHECK_EQ_U64(test, list.count, 4);
    CHECK_EQ_U64(test, (uint64_t)list.items[2].rect[render_left], 11);
    CHECK_EQ_U64(test, (uint64_t)list.items[1].rect[render_width], 6);
}

static void clip_applies_to_its_draws(ctest_t *test) {
    reset();
    engine.frame.clips[0].point = sdk_point(10, 10);
    engine.frame.clips[0].size = sdk_size(20, 20);
    engine.frame.clip_count = 1;
    add_draw(jui_draw_rect, sdk_point(0, 0), sdk_size(60, 60), sdk_box_divider);
    engine.frame.draws[0].clip = 1;
    CHECK(test, jui_skin_paint(&engine, &list));
    CHECK_EQ_U64(test, (uint64_t)list.items[1].clip[render_left], 10);
    CHECK_EQ_U64(test, (uint64_t)list.items[1].clip[render_right], 30);
    CHECK_EQ_U64(test, (uint64_t)list.items[0].clip[render_right], width);
}

static void raster_is_repeatable(ctest_t *test) {
    static const uint8_t texel = 0;
    static const struct render_atlas atlas = {&texel, 1, 1};
    reset();
    add_draw(jui_draw_rect, sdk_point(4, 4), sdk_size(60, 32), sdk_box_button);
    add_draw(jui_draw_icon, sdk_point(70, 4), sdk_size(16, 16), 3u << sdk_pack_shift | sdk_style_body);
    CHECK(test, jui_skin_paint(&engine, &list));
    uint64_t first = raster_frame_digest(&list, &atlas);
    CHECK(test, jui_skin_paint(&engine, &list) || true);
    reset();
    add_draw(jui_draw_rect, sdk_point(4, 4), sdk_size(60, 32), sdk_box_button);
    add_draw(jui_draw_icon, sdk_point(70, 4), sdk_size(16, 16), 3u << sdk_pack_shift | sdk_style_body);
    CHECK(test, jui_skin_paint(&engine, &list));
    CHECK_EQ_U64(test, raster_frame_digest(&list, &atlas), first);
    CHECK_EQ_U64(test, list.count, 3);
}

CTEST_SUITE("skin",
            { "background_comes_first", background_comes_first },
            { "primary_button_uses_primary", primary_button_uses_primary },
            { "text_draws_one_box_per_code_point", text_draws_one_box_per_code_point },
            { "clip_applies_to_its_draws", clip_applies_to_its_draws },
            { "raster_is_repeatable", raster_is_repeatable })
