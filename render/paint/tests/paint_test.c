#include "ctest/ctest.h"
#include "core/host/host.h"
#include "render/paint/paint.h"
#include "theme/theme_axes.h"

enum { capacity = 64, side = 400, unit = paint_scale_unit, double_scale = 240, pixel = 64, opaque = jui_scroll_bar_opaque, half_shown = 128 };

static JuiFrame frame;
static struct render_instance storage[capacity];
static struct render_list list;
static const struct render_surface surface = {side, side, side, side};

static uint32_t paint_boxes(int32_t scale) {
    render_list_reset(&list, storage, capacity, &surface);
    struct paint_target target = {{.list = &list, .atlas = NULL}, {NULL, NULL, NULL, NULL}, scale, {NULL, 0}, 0, 0, 0, false};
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

static void cards_use_their_own_corner(ctest_t *test) {
    static const int32_t wanted[JUI_THEME_ID_COUNT][JUI_THEME_DENSITY_COUNT] = {
        [JUI_THEME_ID_ANT] = {6, 6, 6},
        [JUI_THEME_ID_MATERIAL] = {12, 12, 12},
        [JUI_THEME_ID_WORK] = {16, 12, 12},
    };
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
            CHECK(test, jui_host_theme(theme, JUI_THEME_MODE_LIGHT, density));
            CHECK_EQ_U64(test, (uint64_t)paint_box_style(sdk_box_card, unit).radii[0], (uint64_t)wanted[theme][density] * pixel);
        }
    }
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static bool colours_differ(struct render_colour one, struct render_colour other) {
    return one.red != other.red || one.green != other.green || one.blue != other.blue;
}

static bool same_colour(struct render_colour one, struct render_colour other) {
    return one.alpha == other.alpha && !colours_differ(one, other);
}

static bool same_ground(struct render_colour one, struct render_colour other) {
    return one.alpha != 0 && same_colour(one, other);
}

static void a_warning_card_differs_from_a_plain_one_in_high_contrast(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t mode = 0; mode < JUI_THEME_MODE_COUNT; mode++) {
            CHECK(test, jui_host_theme(theme, mode, JUI_THEME_DENSITY_COMFORTABLE));
            CHECK(test, jui_host_preferences(mode, JUI_THEME_CONTRAST_HIGH, 0, 100));
            struct render_box_style plain = paint_box_style(sdk_box_card, unit);
            struct render_box_style warning = paint_box_style(sdk_box_card_warning, unit);
            CHECK(test, same_ground(plain.fill, warning.fill));
            CHECK(test, colours_differ(warning.border, plain.border));
            CHECK_EQ_U64(test, warning.border_width, plain.border_width);
            CHECK_EQ_U64(test, warning.radii[0], plain.radii[0]);
        }
    }
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, 0, 100));
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void check_day_frame(ctest_t *test, uint32_t theme, uint32_t mode) {
    CHECK(test, jui_host_theme(theme, mode, JUI_THEME_DENSITY_COMFORTABLE));
    struct render_box_style day = paint_box_style(sdk_box_day, unit);
    struct render_box_style warning = paint_box_style(sdk_box_day_warning, unit);
    struct render_box_style error = paint_box_style(sdk_box_day | sdk_variant_error << sdk_variant_shift, unit);
    struct render_box_style button = paint_box_style(sdk_box_button, unit);
    struct render_box_style ring = paint_box_style(sdk_box_focus_ring, unit);
    struct render_box_style past = paint_box_style(sdk_box_placeholder, unit);
    CHECK(test, day.fill.alpha == 0 && warning.fill.alpha == 0 && error.fill.alpha == 0);
    CHECK(test, past.fill.alpha != 0 && past.border_width == 0);
    CHECK_EQ_U64(test, day.border_width, ring.border_width);
    CHECK_EQ_U64(test, warning.border_width, ring.border_width);
    CHECK_EQ_U64(test, error.border_width, ring.border_width);
    CHECK_EQ_U64(test, day.radii[0], button.radii[0]);
    CHECK_EQ_U64(test, warning.radii[0], button.radii[0]);
    CHECK_EQ_U64(test, error.radii[0], button.radii[0]);
    CHECK(test, same_colour(day.border, paint_colour(sdk_token_color_text)));
    CHECK(test, same_colour(warning.border, paint_colour(sdk_token_color_warning_text)));
    CHECK(test, same_colour(error.border, paint_colour(sdk_token_color_error_text)));
}

static void day_frames_match_their_tokens(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t mode = 0; mode < JUI_THEME_MODE_COUNT; mode++) {
            check_day_frame(test, theme, mode);
        }
    }
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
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
    frame.draws[sdk_box_popup].style = sdk_box_card;
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK(test, list.count > sdk_box_count);
    CHECK_EQ_U64(test, list.refused, 0);
}

static uint32_t instances_of(uint32_t box) {
    frame.draw_count = 0;
    add_draw(jui_draw_rect, (JuiRect){sdk_point(10, 10), sdk_size(16, 16)}, box, 0);
    (void)paint_boxes(unit);
    return list.count;
}

static void only_the_marked_boxes_draw_a_tick_or_a_bar(ctest_t *test) {
    CHECK_EQ_U64(test, instances_of(sdk_box_check_off), 1);
    CHECK_EQ_U64(test, instances_of(sdk_box_check_on), 1);
    CHECK(test, instances_of(sdk_box_check_mark) > 1);
    CHECK(test, instances_of(sdk_box_check_mixed) > 1);
    CHECK(test, instances_of(sdk_box_check_mark) != instances_of(sdk_box_check_mixed));
}

static void a_radio_button_is_round_with_a_dot_and_a_check_box_is_not(ctest_t *test) {
    static const int32_t corners[JUI_THEME_ID_COUNT] = {4 * pixel, 2 * pixel, 4 * pixel};
    static const float dots[JUI_THEME_ID_COUNT] = {6.0f, 10.0f, 6.0f};
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        CHECK(test, jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
        CHECK_EQ_U64(test, instances_of(sdk_box_radio_off), 1);
        uint32_t ring = jui_host_token(sdk_token_radio_size);
        CHECK(test, storage[0].radii[0] == 8.0f);
        frame.draw_count = 0;
        add_draw(jui_draw_rect, (JuiRect){sdk_point(10, 10), sdk_size(ring, ring)}, sdk_box_radio_on, 0);
        (void)paint_boxes(unit);
        CHECK_EQ_U64(test, list.count, 2);
        CHECK(test, storage[1].params[1] * 2.0f == dots[theme]);
        CHECK_EQ_U64(test, (uint64_t)paint_box_style(sdk_box_check_off, unit).radii[0], (uint64_t)corners[theme]);
        CHECK_EQ_U64(test, (uint64_t)paint_box_style(sdk_box_check_mixed, unit).radii[0], (uint64_t)corners[theme]);
    }
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void popups_cast_the_theme_shadow(ctest_t *test) {
    frame.draw_count = 0;
    add_draw(jui_draw_rect, (JuiRect){sdk_point(100, 100), sdk_size(100, 100)}, sdk_box_popup, 0);
    JuiHostShadow layer;
    uint32_t layers = 0;
    for (uint32_t i = 0; jui_host_shadow(i, &layer); i++) {
        layers += (layer.colour & 255) != 0 ? 1 : 0;
    }
    CHECK(test, layers > 0);
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK_EQ_U64(test, list.count, layers + 1);
    CHECK_EQ_U64(test, (uint64_t)storage[layers].params[render_param_kind], render_kind_box);
}

static void clips_follow_the_draw(ctest_t *test) {
    frame.draw_count = 0;
    frame.clip_count = 1;
    frame.nodes = 1;
    frame.inner[0] = 1;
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

static void fonts_follow_the_style(ctest_t *test) {
    static struct text_font regular;
    static struct text_font strong;
    static struct text_font code;
    struct paint_fonts fonts = {&regular, &strong, NULL, &code};
    CHECK(test, paint_font_of(&fonts, sdk_style_body) == &regular);
    CHECK(test, paint_font_of(&fonts, sdk_style_caption) == &regular);
    CHECK(test, paint_font_of(&fonts, sdk_style_strong) == &strong);
    CHECK(test, paint_font_of(&fonts, sdk_style_code) == &code);
    CHECK(test, paint_font_of(&fonts, sdk_style_added) == &code);
    CHECK(test, paint_font_of(&fonts, sdk_style_removed) == &code);
    CHECK(test, paint_font_of(&fonts, sdk_style_count) == &regular);
    fonts.code = NULL;
    CHECK(test, paint_font_of(&fonts, sdk_style_code) == &regular);
}

static void nested_clips_meet(ctest_t *test) {
    frame.draw_count = 0;
    frame.clip_count = 2;
    frame.clips[0] = (JuiRect){sdk_point(0, 0), sdk_size(100, 100)};
    frame.clips[1] = (JuiRect){sdk_point(50, 50), sdk_size(100, 100)};
    frame.nodes = 3;
    frame.parent[0] = jui_frame_node_cap;
    frame.parent[1] = 0;
    frame.parent[2] = 1;
    frame.clip[0] = 0;
    frame.inner[0] = 1;
    frame.clip[1] = 1;
    frame.inner[1] = 2;
    frame.clip[2] = 2;
    frame.inner[2] = 2;
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 0), sdk_size(200, 200)}, sdk_box_card, 2);
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 0), sdk_size(200, 200)}, sdk_box_card, 1);
    frame.draws[0].node = 2;
    frame.draws[1].node = 1;
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK(test, storage[0].clip[0] == 50.0f && storage[0].clip[1] == 50.0f && storage[0].clip[2] == 100.0f && storage[0].clip[3] == 100.0f);
    CHECK(test, storage[1].clip[0] == 0.0f && storage[1].clip[2] == 100.0f);
    frame.nodes = 0;
    frame.clip_count = 0;
}

static void the_clip_around_the_caller_does_not_cut_an_overlay(ctest_t *test) {
    frame.draw_count = 0;
    frame.clip_count = 2;
    frame.clips[0] = (JuiRect){sdk_point(0, 0), sdk_size(100, 60)};
    frame.clips[1] = (JuiRect){sdk_point(0, 50), sdk_size(100, 100)};
    frame.nodes = 2;
    frame.parent[0] = jui_frame_node_cap;
    frame.parent[1] = 0;
    frame.clip[0] = 0;
    frame.inner[0] = 1;
    frame.clip[1] = 0;
    frame.inner[1] = 2;
    frame.overlay_count = 1;
    frame.overlays[0] = (JuiOverlay){.node = 1, .caller = 0, .layer = sdk_overlay_anchored};
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 0), sdk_size(200, 200)}, sdk_box_card, 2);
    frame.draws[0].node = 1;
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK(test, storage[0].clip[1] == 50.0f && storage[0].clip[3] == 150.0f);
    frame.nodes = 0;
    frame.clip_count = 0;
    frame.overlay_count = 0;
}

static void scrolled_tree(void) {
    frame.draw_count = 0;
    frame.clip_count = 2;
    frame.clips[0] = (JuiRect){sdk_point(0, 0), sdk_size(100, 100)};
    frame.clips[1] = (JuiRect){sdk_point(0, 0), sdk_size(100, 40)};
    frame.nodes = 3;
    frame.parent[0] = jui_frame_node_cap;
    frame.parent[1] = 0;
    frame.parent[2] = 1;
    frame.clip[0] = 0;
    frame.inner[0] = 1;
    frame.clip[1] = 1;
    frame.inner[1] = 2;
    frame.clip[2] = 2;
    frame.inner[2] = 2;
    frame.scroll_count = 1;
    frame.scrolls[0] = (JuiScroll){.rect = frame.clips[0], .content = 400, .offset = 10, .axis = sdk_axis_vertical, .remainder = 10};
}

static void scrolled_content_moves_with_its_own_clips(ctest_t *test) {
    scrolled_tree();
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 20), sdk_size(50, 50)}, sdk_box_card, 2);
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 20), sdk_size(50, 50)}, sdk_box_card, 1);
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 20), sdk_size(50, 50)}, sdk_box_card, 0);
    frame.draws[0].node = 2;
    frame.draws[1].node = 1;
    frame.draws[2].node = 0;
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK(test, storage[0].rect[1] == 10.0f && storage[0].clip[1] == 0.0f && storage[0].clip[3] == 30.0f);
    CHECK(test, storage[1].rect[1] == 10.0f && storage[1].clip[1] == 0.0f && storage[1].clip[3] == 100.0f);
    CHECK(test, storage[2].rect[1] == 20.0f);
    CHECK_EQ_U64(test, paint_boxes(double_scale), 0);
    CHECK(test, storage[0].rect[1] == 20.0f && storage[0].clip[3] == 60.0f);
    frame.nodes = 0;
    frame.clip_count = 0;
    frame.scroll_count = 0;
}

static bool placed(const struct render_instance *instance, const float *expected) {
    return instance != NULL && instance->rect[0] == expected[0] && instance->rect[1] == expected[1] && instance->rect[2] == expected[2] &&
           instance->rect[3] == expected[3];
}

static struct render_instance *bar(struct paint_scroll scroll, int32_t scale) {
    render_list_reset(&list, storage, capacity, &surface);
    struct paint_target target = {{.list = &list, .atlas = NULL}, {NULL, NULL, NULL, NULL}, scale, {NULL, 0}, 0, 0, 0, false};
    return paint_scrollbar(&target, &scroll) ? &storage[0] : NULL;
}

static void a_bar_is_cut_by_the_views_around_it(ctest_t *test) {
    scrolled_tree();
    frame.scrolls[0].rect = (JuiRect){sdk_point(0, 0), sdk_size(100, 60)};
    frame.clips[0] = frame.scrolls[0].rect;
    render_list_reset(&list, storage, capacity, &surface);
    struct paint_target target = {{.list = &list, .atlas = NULL}, {NULL, NULL, NULL, NULL}, unit, {NULL, 0}, 0, 0, 0, false};
    struct paint_scroll inner = {{sdk_point(0, 40), sdk_size(100, 200)}, 800, 0, sdk_axis_vertical, 0, opaque, {0, 10}, 0};
    paint_clip_around(&target, &frame, 1);
    CHECK(test, paint_scrollbar(&target, &inner));
    CHECK(test, storage[0].rect[1] == 32.0f && storage[0].rect[3] == 49.0f);
    CHECK(test, storage[0].clip[1] == 0.0f && storage[0].clip[3] == 60.0f);
    frame.nodes = 0;
    frame.clip_count = 0;
    frame.scroll_count = 0;
}

static void scrollbar_thumb_follows_the_offset(ctest_t *test) {
    JuiRect view = {sdk_point(0, 0), sdk_size(100, 200)};
    CHECK(test, bar((struct paint_scroll){view, 200, 0, sdk_axis_vertical, 0, opaque, {0, 0}, 0}, unit) == NULL);
    struct render_instance *top = bar((struct paint_scroll){view, 800, 0, sdk_axis_vertical, 0, opaque, {0, 0}, 0}, unit);
    CHECK(test, placed(top, (const float[]){92.0f, 2.0f, 6.0f, 49.0f}));
    CHECK_EQ_U64(test, top->fill[render_alpha], 0x66);
    struct render_instance *end = bar((struct paint_scroll){view, 800, 600, sdk_axis_vertical, 0, opaque, {0, 0}, 0}, unit);
    CHECK(test, placed(end, (const float[]){92.0f, 149.0f, 6.0f, 49.0f}));
    struct render_instance *past = bar((struct paint_scroll){view, 800, 9000, sdk_axis_vertical, 0, opaque, {0, 0}, 0}, unit);
    CHECK(test, placed(past, (const float[]){92.0f, 149.0f, 6.0f, 49.0f}));
    struct render_instance *long_list = bar((struct paint_scroll){view, 400000, 0, sdk_axis_vertical, 0, opaque, {0, 0}, 0}, unit);
    CHECK(test, placed(long_list, (const float[]){92.0f, 2.0f, 6.0f, 24.0f}));
    struct render_instance *touch_list = bar((struct paint_scroll){view, 400000, 0, sdk_axis_vertical, paint_bar_touch, opaque, {0, 0}, 0}, unit);
    CHECK(test, placed(touch_list, (const float[]){92.0f, 2.0f, 6.0f, 44.0f}));
    struct render_instance *moved = bar((struct paint_scroll){view, 800, 0, sdk_axis_vertical, 0, opaque, {20, 30}, 0}, unit);
    CHECK(test, placed(moved, (const float[]){72.0f, -28.0f, 6.0f, 49.0f}));
    struct render_instance *fine_bar = bar((struct paint_scroll){view, 400, 100, sdk_axis_vertical, 0, opaque, {0, 0}, 128}, double_scale);
    float fine_top = fine_bar->rect[1];
    struct render_instance *whole_bar = bar((struct paint_scroll){view, 400, 100, sdk_axis_vertical, 0, opaque, {0, 0}, 0}, double_scale);
    CHECK(test, fine_top > whole_bar->rect[1]);
}

static void scrollbar_widens_on_hover_and_scales(ctest_t *test) {
    JuiRect view = {sdk_point(10, 0), sdk_size(300, 50)};
    uint32_t hover = sdk_variant_hover;
    uint32_t full = 256u << paint_bar_wide_shift;
    struct render_instance *wide = bar((struct paint_scroll){view, 600, 0, sdk_axis_horizontal, hover | full, opaque, {0, 0}, 0}, unit);
    CHECK(test, placed(wide, (const float[]){12.0f, 38.0f, 148.0f, 10.0f}));
    CHECK_EQ_U64(test, wide->fill[render_alpha], 0x99);
    struct render_instance *half =
        bar((struct paint_scroll){view, 600, 0, sdk_axis_horizontal, hover | (128u << paint_bar_wide_shift), opaque, {0, 0}, 0}, unit);
    CHECK(test, placed(half, (const float[]){12.0f, 40.0f, 148.0f, 8.0f}));
    struct render_instance *pressed = bar((struct paint_scroll){view, 600, 0, sdk_axis_horizontal, sdk_variant_pressed | full, opaque, {0, 0}, 0}, unit);
    CHECK(test, pressed != NULL);
    CHECK_EQ_U64(test, pressed->fill[render_alpha], 0xCC);
    struct render_instance *doubled = bar((struct paint_scroll){view, 600, 300, sdk_axis_horizontal, 0, opaque, {0, 0}, 0}, double_scale);
    CHECK(test, placed(doubled, (const float[]){320.0f, 84.0f, 296.0f, 12.0f}));
}

static void scrollbar_track_and_fade_come_from_the_theme(ctest_t *test) {
    JuiRect view = {sdk_point(0, 0), sdk_size(100, 200)};
    struct render_instance *hidden = bar((struct paint_scroll){view, 800, 0, sdk_axis_vertical, 0, 0, {0, 0}, 0}, unit);
    CHECK(test, hidden == NULL);
    struct render_instance *faint = bar((struct paint_scroll){view, 800, 0, sdk_axis_vertical, 0, half_shown, {0, 0}, 0}, unit);
    CHECK(test, faint != NULL);
    CHECK_EQ_U64(test, faint->fill[render_alpha], 0x66 * half_shown / opaque);
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    uint32_t wide = sdk_variant_hover | (256u << paint_bar_wide_shift);
    struct render_instance *rail = bar((struct paint_scroll){view, 800, 0, sdk_axis_vertical, wide, opaque, {0, 0}, 0}, unit);
    CHECK(test, placed(rail, (const float[]){86.0f, 2.0f, 12.0f, 196.0f}));
    CHECK(test, rail != NULL && rail->fill[render_alpha] > 0 && rail->fill[render_alpha] < 0x40);
    CHECK(test, placed(rail + 1, (const float[]){86.0f, 2.0f, 12.0f, 49.0f}));
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void press_wave_spreads_outside_and_turns_red_on_error(ctest_t *test) {
    frame.draw_count = 0;
    add_draw(jui_draw_rect, (JuiRect){sdk_point(20, 20), sdk_size(80, 32)}, sdk_box_button | sdk_variant_error << sdk_variant_shift, 0);
    frame.ways.effect = (JuiWayEffect){0, UINT32_MAX, 128, 128, jui_way_effect_wave};
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK_EQ_U64(test, list.count, 2);
    CHECK(test, storage[1].rect[0] == 17.0f && storage[1].rect[2] == 86.0f);
    CHECK(test, storage[1].params[render_param_border] == 3.0f);
    CHECK_EQ_U64(test, storage[1].fill[render_alpha], 0);
    CHECK_EQ_U64(test, storage[1].edge[render_red], 0xbf);
    frame.ways.effect.kind = jui_way_effect_none;
}

static void press_ripple_respects_contrast_and_shift(ctest_t *test) {
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    scrolled_tree();
    add_draw(jui_draw_rect, (JuiRect){sdk_point(10, 20), sdk_size(80, 32)}, sdk_box_button_primary, 0);
    frame.draws[0].node = 1;
    frame.ways.effect = (JuiWayEffect){0, sdk_point(20, 16), 128, 256, jui_way_effect_ripple};
    CHECK_EQ_U64(test, paint_boxes(unit), 0);
    CHECK_EQ_U64(test, list.count, 2);
    CHECK_EQ_U64(test, storage[1].fill[render_alpha], 14);
    CHECK(test, storage[1].extra[0] == 30.0f && storage[1].extra[1] == 26.0f && storage[1].extra[2] > 1.0f);
    frame.ways.effect.kind = jui_way_effect_none;
    frame.nodes = 0;
    frame.clip_count = 0;
    frame.scroll_count = 0;
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void fine_shift_moves_whole_node_when_marked(ctest_t *test) {
    scrolled_tree();
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 20), sdk_size(50, 50)}, sdk_box_card, 1);
    add_draw(jui_draw_rect, (JuiRect){sdk_point(0, 20), sdk_size(50, 50)}, sdk_box_card, 0);
    frame.draws[0].node = 1;
    frame.draws[1].node = 0;
    render_list_reset(&list, storage, capacity, &surface);
    struct paint_target target = {{.list = &list, .atlas = NULL}, {NULL, NULL, NULL, NULL}, unit, {NULL, 0}, 0, 0, 64, false};
    CHECK_EQ_U64(test, paint_frame(&target, &frame), 0);
    CHECK(test, storage[0].rect[1] == 9.0f && storage[1].rect[1] == 20.0f);
    frame.scrolls[0].whole = 1;
    target.fine_whole = true;
    render_list_reset(&list, storage, capacity, &surface);
    CHECK_EQ_U64(test, paint_frame(&target, &frame), 0);
    CHECK(test, storage[0].rect[1] == 9.0f && storage[1].rect[1] == 9.0f);
    frame.nodes = 0;
    frame.clip_count = 0;
    frame.scroll_count = 0;
}

CTEST_SUITE("paint",
            {"fine_shift_moves_whole_node_when_marked", fine_shift_moves_whole_node_when_marked},
            {"cards_use_their_own_corner", cards_use_their_own_corner},
            {"day_frames_match_their_tokens", day_frames_match_their_tokens},
            {"a_warning_card_differs_from_a_plain_one_in_high_contrast", a_warning_card_differs_from_a_plain_one_in_high_contrast},
            {"press_wave_spreads_outside_and_turns_red_on_error", press_wave_spreads_outside_and_turns_red_on_error},
            {"press_ripple_respects_contrast_and_shift", press_ripple_respects_contrast_and_shift},
            {"a_bar_is_cut_by_the_views_around_it", a_bar_is_cut_by_the_views_around_it},
            {"scrollbar_track_and_fade_come_from_the_theme", scrollbar_track_and_fade_come_from_the_theme},
            {"colours_come_from_the_host_tokens", colours_come_from_the_host_tokens},
            {"variants_change_the_look", variants_change_the_look},
            {"scale_multiplies_geometry", scale_multiplies_geometry},
            {"every_box_kind_draws_once", every_box_kind_draws_once},
            {"only_the_marked_boxes_draw_a_tick_or_a_bar", only_the_marked_boxes_draw_a_tick_or_a_bar},
            {"a_radio_button_is_round_with_a_dot_and_a_check_box_is_not", a_radio_button_is_round_with_a_dot_and_a_check_box_is_not},
            {"popups_cast_the_theme_shadow", popups_cast_the_theme_shadow},
            {"clips_follow_the_draw", clips_follow_the_draw},
            {"text_and_icons_need_fonts", text_and_icons_need_fonts},
            {"fonts_follow_the_style", fonts_follow_the_style},
            {"nested_clips_meet", nested_clips_meet},
            {"the_clip_around_the_caller_does_not_cut_an_overlay", the_clip_around_the_caller_does_not_cut_an_overlay},
            {"scrolled_content_moves_with_its_own_clips", scrolled_content_moves_with_its_own_clips},
            {"scrollbar_thumb_follows_the_offset", scrollbar_thumb_follows_the_offset},
            {"scrollbar_widens_on_hover_and_scales", scrollbar_widens_on_hover_and_scales})
