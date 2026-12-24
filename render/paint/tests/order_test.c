#include <string.h>

#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "render/paint/paint.h"

enum { capacity = 16, side = 200, unit = paint_scale_unit, pixels = render_subpixels };

static JuiFrame frame;
static struct render_instance storage[capacity];
static struct render_list list;
static const struct render_surface surface = {side, side, side, side};
static struct paint_image pictures[1];

static void paint_with(uint32_t count) {
    render_list_reset(&list, storage, capacity, &surface);
    struct paint_target target = {{.list = &list, .atlas = NULL}, {NULL, NULL, NULL, NULL}, unit, {pictures, count}};
    paint_frame(&target, &frame);
}

static void add_draw(uint32_t kind, uint32_t style) {
    frame.draws[frame.draw_count++] = (JuiDraw){kind, sdk_point(10, 10), sdk_size(40, 30), style, 0, 0, 0, 0};
}

static float kind_of(uint32_t index) {
    return storage[index].params[render_param_kind];
}

static void a_scrim_paints_between_the_draws_around_it(ctest_t *test) {
    memset(&frame, 0, sizeof frame);
    add_draw(jui_draw_rect, sdk_box_card);
    add_draw(jui_draw_scrim, jui_motion_full);
    add_draw(jui_draw_rect, sdk_box_button_primary);
    paint_with(0);
    CHECK(test, list.count >= 3);
    uint32_t scrim = list.count - 2;
    CHECK(test, kind_of(scrim) == (float)render_kind_box);
    CHECK(test, storage[scrim].clip[2] == (float)side && storage[scrim].rect[2] == (float)side);
    CHECK(test, storage[scrim].fill[3] > 0 && storage[scrim].fill[3] < 255);
    CHECK(test, storage[scrim - 1].rect[2] != (float)side);
}

static void a_ready_image_paints_its_texels_in_order(ctest_t *test) {
    memset(&frame, 0, sizeof frame);
    add_draw(jui_draw_image, 0);
    add_draw(jui_draw_rect, sdk_box_divider);
    pictures[0] = (struct paint_image){0, 1};
    paint_with(1);
    CHECK_EQ_U64(test, list.count, 2);
    CHECK(test, kind_of(0) == (float)render_kind_image);
    CHECK(test, kind_of(1) == (float)render_kind_box);
}

static void an_unresolved_image_paints_a_placeholder(ctest_t *test) {
    memset(&frame, 0, sizeof frame);
    add_draw(jui_draw_image, 0);
    pictures[0] = (struct paint_image){0, 0};
    paint_with(1);
    CHECK_EQ_U64(test, list.count, 1);
    CHECK(test, kind_of(0) == (float)render_kind_box);
    paint_with(0);
    CHECK_EQ_U64(test, list.count, 1);
    CHECK(test, kind_of(0) == (float)render_kind_box);
}

static void the_error_style_reads_the_error_colour(ctest_t *test) {
    struct render_colour error = paint_colour(sdk_token_color_error);
    struct render_colour text = paint_colour(sdk_token_color_text);
    CHECK(test, error.red != text.red || error.green != text.green || error.blue != text.blue);
    CHECK(test, error.alpha > 0);
}

CTEST_SUITE("paint_order",
            {"a_scrim_paints_between_the_draws_around_it", a_scrim_paints_between_the_draws_around_it},
            {"a_ready_image_paints_its_texels_in_order", a_ready_image_paints_its_texels_in_order},
            {"an_unresolved_image_paints_a_placeholder", an_unresolved_image_paints_a_placeholder},
            {"the_error_style_reads_the_error_colour", the_error_style_reads_the_error_colour})
