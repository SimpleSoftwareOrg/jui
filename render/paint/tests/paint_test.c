#include "ctest/ctest.h"
#include "render/paint/paint.h"

enum { capacity = 64, side = 400, unit = paint_scale_unit, double_scale = 240, pixel = 64 };

static JuiFrame frame;
static struct render_instance storage[capacity];
static struct render_list list;
static const struct render_surface surface = {side, side, side, side};

static uint32_t paint_boxes(int32_t scale) {
    render_list_reset(&list, storage, capacity, &surface);
    struct paint_target target = {{&list, NULL}, {NULL, NULL, NULL}, scale};
    return paint_frame(&target, &frame);
}

static void add_draw(uint32_t kind, JuiRect rect, uint32_t style, uint32_t clip) {
    JuiDraw *draw = &frame.draws[frame.draw_count++];
    *draw = (JuiDraw){kind, rect.point, rect.size, style, 0, 0, clip, 0};
}

static void colours_come_from_the_host_tokens(ctest_t *test) {
    struct render_colour primary = paint_colour(sdk_token_color_primary);
    CHECK_EQ_U64(test, primary.red, 0x16);
    CHECK_EQ_U64(test, primary.green, 0x77);
    CHECK_EQ_U64(test, primary.blue, 0xff);
    CHECK_EQ_U64(test, primary.alpha, 0xff);
    CHECK_EQ_U64(test, paint_colour(sdk_token_count).alpha, 0);
}

static void variants_change_the_look(ctest_t *test) {
    struct render_box_style plain = paint_box_style(sdk_box_button_primary, unit);
    struct render_box_style hovered = paint_box_style(sdk_box_button_primary | sdk_variant_hover << sdk_variant_shift, unit);
    struct render_box_style field = paint_box_style(sdk_box_field | sdk_variant_focused << sdk_variant_shift, unit);
    struct render_box_style disabled = paint_box_style(sdk_box_button_primary | sdk_variant_disabled << sdk_variant_shift, unit);
    CHECK_EQ_U64(test, plain.fill.green, 0x77);
    CHECK_EQ_U64(test, hovered.fill.green, 0x96);
    CHECK_EQ_U64(test, field.border.green, 0x77);
    CHECK_EQ_U64(test, disabled.fill.alpha, 0x0a);
    CHECK_EQ_U64(test, plain.border_width, 0);
    CHECK_EQ_U64(test, (uint64_t)plain.radii[0], 6 * pixel);
}

static void scale_multiplies_geometry(ctest_t *test) {
    JuiRect rect = {sdk_point(10, 20), sdk_size(30, 40)};
    struct render_area area = paint_area(&rect, double_scale);
    CHECK_EQ_U64(test, (uint64_t)area.left, 20 * pixel);
    CHECK_EQ_U64(test, (uint64_t)area.height, 80 * pixel);
    CHECK_EQ_U64(test, (uint64_t)paint_box_style(sdk_box_card, double_scale).border_width, 2 * pixel);
}

static void every_box_kind_draws_once(ctest_t *test) {
    frame.draw_count = 0;
    for (uint32_t box = 0; box < sdk_box_count; box++) {
        JuiRect rect = {sdk_point(box * 20, box * 10), sdk_size(18, 8)};
        add_draw(jui_draw_rect, rect, box, 0);
    }
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK_EQ_U64(test, list.count, sdk_box_count);
    CHECK_EQ_U64(test, list.refused, 0);
}

static void clips_follow_the_draw(ctest_t *test) {
    frame.draw_count = 0;
    frame.clip_count = 1;
    frame.clips[0] = (JuiRect){sdk_point(5, 5), sdk_size(50, 50)};
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 0), sdk_size(100, 100)}, sdk_box_card, 1);
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 0), sdk_size(100, 100)}, sdk_box_card, 0);
    paint_boxes(unit);
    CHECK_EQ_U64(test, list.count, 2);
    CHECK(test, storage[0].clip[2] == 55.0f);
    CHECK(test, storage[1].clip[2] == (float)side);
}

static void text_and_icons_need_fonts(ctest_t *test) {
    frame.draw_count = 0;
    frame.text_used = 2;
    frame.text[0] = 'h';
    frame.text[1] = 'i';
    add_draw(jui_draw_text, (JuiRect){sdk_point(0, 0), sdk_size(16, 22)}, sdk_style_body, 0);
    frame.draws[0].text_length = 2;
    add_draw(jui_draw_icon, (JuiRect){sdk_point(0, 0), sdk_size(16, 16)}, 4u << sdk_pack_shift, 0);
    add_draw(jui_draw_text, (JuiRect){sdk_point(0, 0), sdk_size(16, 22)}, sdk_style_body, 0);
    frame.draws[2].text_offset = 1;
    frame.draws[2].text_length = 9;
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK_EQ_U64(test, list.count, 0);
}

CTEST_SUITE("paint",
            {"colours_come_from_the_host_tokens", colours_come_from_the_host_tokens},
            {"variants_change_the_look", variants_change_the_look},
            {"scale_multiplies_geometry", scale_multiplies_geometry},
            {"every_box_kind_draws_once", every_box_kind_draws_once},
            {"clips_follow_the_draw", clips_follow_the_draw},
            {"text_and_icons_need_fonts", text_and_icons_need_fonts})
