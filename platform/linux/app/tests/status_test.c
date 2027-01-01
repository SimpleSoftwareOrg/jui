#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "platform/linux/app/src/status.h"
#include "platform/linux/transport/transport.h"
#include "render/raster/raster.h"
#include "text/atlas/atlas.h"
#include "text/font/font.h"
#include "text/layout/layout.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "tools/fonts/chunks/noto_semibold_latin.h"

enum {
    test_width = 320,
    test_title_height = 36,
    test_bar_height = 28,
    test_frame_height = test_title_height + test_bar_height,
    test_scale = 120,
    test_subpixel = 64,
    test_chrome_instances = 64,
    test_atlas_rounds = 16,
    test_atlas_glyphs = 64,
};

struct chrome_fixture {
    struct text_atlas atlas;
    struct font_face regular_face;
    struct font_face strong_face;
    struct text_font regular;
    struct text_font strong;
    struct render_list list;
    const char *bar_text;
    bool bar_used_atlas;
};

static AccessTree test_tree;
static struct chrome_fixture fixture;
static uint8_t atlas_texels[app_chrome_side * app_chrome_side * text_atlas_texel_bytes];
static struct render_instance chrome_items[test_chrome_instances];
static uint8_t frame_pixels[test_width * test_frame_height * raster_pixel_bytes];
static uint8_t reference_title[test_width * test_title_height * raster_pixel_bytes];
static uint8_t reference_frame[sizeof frame_pixels];

static bool reset_fixture_atlas(void *context) {
    struct chrome_fixture *state = (struct chrome_fixture *)context;
    if (!text_atlas_reset(&state->atlas, atlas_texels, app_chrome_side)) {
        return false;
    }
    state->regular = (struct text_font){.count = 1, .faces = {&state->regular_face}, .atlas_faces = {text_atlas_add_face(&state->atlas, &state->regular_face)}};
    state->strong = (struct text_font){.count = 1, .faces = {&state->strong_face}, .atlas_faces = {text_atlas_add_face(&state->atlas, &state->strong_face)}};
    return true;
}

static bool open_fixture(void) {
    if (!font_open(&fixture.regular_face, noto_regular_latin, (uint32_t)noto_regular_latin_len) ||
        !font_open(&fixture.strong_face, noto_semibold_latin, (uint32_t)noto_semibold_latin_len)) {
        return false;
    }
    fixture.bar_used_atlas = false;
    fixture.bar_text = "Disconnected, retrying every 2 s";
    return reset_fixture_atlas(&fixture);
}

static uint32_t paint_fixture_title(void *context) {
    struct chrome_fixture *state = (struct chrome_fixture *)context;
    struct render_surface surface = {test_width, test_title_height, app_chrome_side, app_chrome_side};
    render_list_reset(&state->list, chrome_items, test_chrome_instances, &surface);
    struct render_box_style fill = {{0, 0, 0, 0}, 0, {255, 255, 255, 255}, {0, 0, 0, 0}};
    struct render_area whole = {0, 0, test_width * test_subpixel, test_title_height * test_subpixel};
    (void)render_list_box(&state->list, &whole, &fill);
    struct render_colour ink = {0, 0, 0, 224};
    struct text_style title_style = {&state->strong, 14 * test_subpixel, ink};
    struct text_style icon_style = {&state->regular, 16 * test_subpixel, ink};
    struct text_canvas canvas = {.list = &state->list, .atlas = &state->atlas};
    const char *title = "JUI \xE2\x80\x94 Linux";
    const char *min_mark = "\xE2\x80\x93";
    const char *close_mark = "\xC3\x97";
    uint32_t missing = 0;
    missing += text_draw(&canvas, &title_style, (struct text_span){(const uint8_t *)title, (uint32_t)strlen(title)},
                         (struct text_pen){14 * test_subpixel, 9 * test_subpixel + text_ascent(&title_style)});
    missing += text_draw(&canvas, &icon_style, (struct text_span){(const uint8_t *)min_mark, (uint32_t)strlen(min_mark)},
                         (struct text_pen){(test_width - 121) * test_subpixel, 7 * test_subpixel + text_ascent(&icon_style)});
    missing += text_draw(&canvas, &icon_style, (struct text_span){(const uint8_t *)close_mark, (uint32_t)strlen(close_mark)},
                         (struct text_pen){(test_width - 29) * test_subpixel, 7 * test_subpixel + text_ascent(&icon_style)});
    return missing;
}

static uint32_t paint_fixture_bar(void *context) {
    struct chrome_fixture *state = (struct chrome_fixture *)context;
    struct app_status_bar bar = {
        &state->atlas, &state->regular, &state->list, chrome_items, test_chrome_instances,
        state->bar_text, test_width, test_bar_height, test_width, test_bar_height, test_scale,
    };
    return app_status_draw_bar(&bar);
}

static struct app_status_chrome run_chrome(uint8_t *pixels, bool disconnected) {
    struct app_status_chrome chrome = {
        &fixture.atlas, &fixture.list, &fixture, reset_fixture_atlas, paint_fixture_title, paint_fixture_bar,
        pixels, test_width, test_frame_height, test_title_height, test_bar_height, disconnected, &fixture.bar_used_atlas, 0, 0,
    };
    app_status_draw_chrome(&chrome);
    return chrome;
}

static void status_state_for_each_transport_state(ctest_t *test) {
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_waiting, 0, 5), app_status_connected);
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_connecting, 0, 0), app_status_connected);
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_open, 0, 0), app_status_connected);
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_open, 2, 0), app_status_connected);
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_ended, 2, 0), app_status_connected);
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_waiting, 1, 5), app_status_waiting);
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_waiting, 1, 0), app_status_connecting);
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_connecting, 1, 0), app_status_connecting);
    CHECK_EQ_U64(test, app_status_phase_of(false, transport_state_connecting, 1, 5), app_status_connecting);
    CHECK_EQ_U64(test, app_status_phase_of(true, transport_state_waiting, 2, 5), app_status_connected);
    CHECK_EQ_U64(test, app_status_phase_of(true, transport_state_connecting, 2, 0), app_status_connected);

    char buffer[app_status_bytes];
    app_status_format(app_status_waiting, 4, buffer, sizeof buffer);
    CHECK(test, strcmp(buffer, "Disconnected, retrying every 4 s") == 0);
    app_status_format(app_status_connecting, 0, buffer, sizeof buffer);
    CHECK(test, strcmp(buffer, "Disconnected, connecting...") == 0);
    CHECK(test, strstr(buffer, "0 s") == NULL);
    app_status_format(app_status_connected, 0, buffer, sizeof buffer);
    CHECK(test, buffer[0] == 0);
}

static void access_node_changes_only_on_state_change(ctest_t *test) {
    struct app_status_view view;
    memset(&view, 0, sizeof view);
    access_reset(&test_tree);
    struct app_status_place place = {test_title_height, test_width, test_bar_height};
    bool access_changed = false;

    struct app_status_input first = {false, transport_state_waiting, 1, 10, 10};
    CHECK(test, app_status_step(&view, &first, &access_changed));
    CHECK(test, access_changed);
    CHECK(test, strcmp(view.text, "Disconnected, retrying every 10 s") == 0);
    CHECK(test, app_status_apply_access(&test_tree, view.phase, place));
    const AccessNode *node = access_node(&test_tree, app_status_node_id);
    CHECK(test, node != NULL);
    CHECK_EQ_I64(test, node->top, test_title_height);
    CHECK(test, strcmp(access_name(&test_tree, node), "Disconnected") == 0);

    struct app_status_input tick = {false, transport_state_waiting, 1, 9, 10};
    CHECK(test, !app_status_step(&view, &tick, &access_changed));
    CHECK(test, !access_changed);
    CHECK(test, strcmp(view.text, "Disconnected, retrying every 10 s") == 0);

    struct app_status_input backed_off = {false, transport_state_waiting, 2, 20, 20};
    CHECK(test, app_status_step(&view, &backed_off, &access_changed));
    CHECK(test, !access_changed);
    CHECK(test, strcmp(view.text, "Disconnected, retrying every 20 s") == 0);

    struct app_status_input later = {false, transport_state_waiting, 2, 15, 20};
    CHECK(test, !app_status_step(&view, &later, &access_changed));
    CHECK(test, !access_changed);

    struct app_status_input retry = {false, transport_state_connecting, 2, 0, 0};
    CHECK(test, app_status_step(&view, &retry, &access_changed));
    CHECK(test, access_changed);
    CHECK(test, app_status_apply_access(&test_tree, view.phase, place));
    node = access_node(&test_tree, app_status_node_id);
    CHECK(test, node != NULL);
    CHECK(test, strcmp(access_name(&test_tree, node), "Connecting") == 0);

    struct app_status_input opened = {false, transport_state_open, 0, 0, 0};
    CHECK(test, app_status_step(&view, &opened, &access_changed));
    CHECK(test, access_changed);
    CHECK(test, app_status_apply_access(&test_tree, view.phase, place));
    CHECK(test, access_node(&test_tree, app_status_node_id) == NULL);
}

static void access_node_reapplied_once_after_reset(ctest_t *test) {
    struct app_status_place place = {test_title_height, test_width, test_bar_height};
    access_reset(&test_tree);
    CHECK(test, !app_status_follow_access(&test_tree, app_status_connected, place));
    CHECK(test, app_status_follow_access(&test_tree, app_status_waiting, place));
    CHECK(test, !app_status_follow_access(&test_tree, app_status_waiting, place));
    CHECK(test, access_node(&test_tree, app_status_node_id) != NULL);

    access_reset(&test_tree);
    CHECK(test, access_node(&test_tree, app_status_node_id) == NULL);
    CHECK(test, app_status_follow_access(&test_tree, app_status_waiting, place));
    CHECK(test, !app_status_follow_access(&test_tree, app_status_waiting, place));
    const AccessNode *node = access_node(&test_tree, app_status_node_id);
    CHECK(test, node != NULL);
    CHECK(test, strcmp(access_name(&test_tree, node), "Disconnected") == 0);
}

static uint32_t count_fill_pixels(const uint8_t *pixels, int32_t top, int32_t height) {
    uint32_t hits = 0;
    for (int32_t row = top; row < top + height; row++) {
        for (int32_t col = 0; col < test_width; col++) {
            const uint8_t *pixel = pixels + ((size_t)row * test_width + (size_t)col) * raster_pixel_bytes;
            if (pixel[0] == 255 && pixel[1] == 241 && pixel[2] == 184) {
                hits++;
            }
        }
    }
    return hits;
}

static uint32_t count_ink_pixels(const uint8_t *pixels, int32_t top, int32_t height) {
    uint32_t hits = 0;
    for (int32_t row = top; row < top + height; row++) {
        for (int32_t col = 0; col < test_width; col++) {
            const uint8_t *pixel = pixels + ((size_t)row * test_width + (size_t)col) * raster_pixel_bytes;
            if (pixel[0] < 120 && pixel[1] < 120 && pixel[2] < 100) {
                hits++;
            }
        }
    }
    return hits;
}

static void chrome_atlas_resets_between_title_and_bar(ctest_t *test) {
    CHECK(test, open_fixture());
    struct app_status_chrome initial = run_chrome(frame_pixels, false);
    CHECK_EQ_U64(test, initial.title_missing, 0);
    CHECK_EQ_U64(test, initial.bar_missing, 0);
    memcpy(reference_title, frame_pixels, sizeof reference_title);
    CHECK(test, count_ink_pixels(reference_title, 0, test_title_height) > 50);

    struct app_status_chrome down = run_chrome(frame_pixels, true);
    CHECK_EQ_U64(test, down.title_missing, 0);
    CHECK_EQ_U64(test, down.bar_missing, 0);
    CHECK(test, fixture.bar_used_atlas);
    CHECK(test, count_fill_pixels(frame_pixels, test_title_height, test_bar_height) > 1000);
    CHECK(test, count_ink_pixels(frame_pixels, test_title_height, test_bar_height) > 50);
    CHECK(test, memcmp(frame_pixels, reference_title, sizeof reference_title) == 0);

    struct app_status_chrome reconnected = run_chrome(frame_pixels, false);
    CHECK_EQ_U64(test, reconnected.title_missing, 0);
    CHECK_EQ_U64(test, reconnected.bar_missing, 0);
    CHECK(test, !fixture.bar_used_atlas);
    CHECK(test, memcmp(frame_pixels, reference_title, sizeof reference_title) == 0);
}

static void the_title_and_the_page_draw_new_letters_in_one_frame(ctest_t *test) {
    static struct text_atlas page;
    struct text_atlas_upload tile = {0};
    CHECK(test, open_fixture());
    CHECK_EQ_U64(test, run_chrome(reference_frame, false).title_missing, 0);
    CHECK(test, open_fixture());
    CHECK(test, text_atlas_reset(&page, NULL, app_chrome_side));
    CHECK(test, text_atlas_lookup(&page, text_atlas_add_face(&page, &fixture.regular_face), font_glyph(&fixture.regular_face, 'W')) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&page, 1), 1);
    CHECK(test, run_chrome(frame_pixels, false).title_missing > 0);
    CHECK(test, text_atlas_take_upload(&page, &tile));
    CHECK_EQ_U64(test, run_chrome(frame_pixels, false).title_missing, 0);
    CHECK(test, memcmp(frame_pixels, reference_frame, sizeof reference_title) == 0);
}

static uint32_t missing_of(const char *text) {
    struct app_status_title title = {&fixture.atlas, &fixture.regular, &fixture.strong, &fixture.list, chrome_items, test_chrome_instances, text};
    return reset_fixture_atlas(&fixture) ? app_status_title_missing(&title) : UINT32_MAX;
}

static void a_title_with_too_many_letters_is_known(ctest_t *test) {
    CHECK(test, open_fixture());
    CHECK_EQ_U64(test, missing_of("JUI \xE2\x80\x94 Linux"), 0);
    CHECK_EQ_U64(test, missing_of("Factory"), 0);
    CHECK_EQ_U64(test, missing_of("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW"), 0);
    CHECK(test, missing_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ123456") > 0);
}

static void a_title_at_the_limit_of_the_store_fits(ctest_t *test) {
    CHECK(test, open_fixture());
    CHECK_EQ_U64(test, missing_of("abcdefghijklmnopqr"), 0);
    CHECK(test, missing_of("abcdefghijklmnopqrs") > 0);
    CHECK_EQ_U64(test, missing_of("ABCDEFGHIJK"), 0);
    CHECK(test, missing_of("ABCDEFGHIJKL") > 0);
}

static void single_chrome_atlas_fits_every_bar_string(ctest_t *test) {
    static const char *const bar_strings[] = {
        "Disconnected, connecting...",
        "Disconnected, retrying every 1 s",
        "Disconnected, retrying every 2 s",
        "Disconnected, retrying every 3 s",
        "Disconnected, retrying every 4 s",
        "Disconnected, retrying every 5 s",
        "Disconnected, retrying every 6 s",
        "Disconnected, retrying every 7 s",
        "Disconnected, retrying every 8 s",
        "Disconnected, retrying every 9 s",
        "Disconnected, retrying every 10 s",
        "Disconnected, retrying every 16 s",
        "Disconnected, retrying every 30 s",
        "Disconnected, retrying every 60 s",
    };
    CHECK(test, open_fixture());
    for (size_t index = 0; index < sizeof bar_strings / sizeof bar_strings[0]; index++) {
        fixture.bar_text = bar_strings[index];
        struct app_status_chrome result = run_chrome(frame_pixels, true);
        CHECK_EQ_U64(test, result.title_missing, 0);
        CHECK_EQ_U64(test, result.bar_missing, 0);
        CHECK(test, count_ink_pixels(frame_pixels, test_title_height, test_bar_height) > 50);
    }
}

static void status_wait_stays_bounded_while_disconnected(ctest_t *test) {
    CHECK_EQ_I64(test, app_status_wait(0, true), app_status_wait_min_ms);
    CHECK_EQ_I64(test, app_status_wait(-1, true), app_status_wait_min_ms);
    CHECK_EQ_I64(test, app_status_wait(500, true), 500);
    CHECK_EQ_I64(test, app_status_wait(5000, true), app_status_wait_max_ms);
    CHECK_EQ_I64(test, app_status_wait(0, false), 0);
    CHECK_EQ_I64(test, app_status_wait(-1, false), -1);
}

static void access_node_follows_resize_while_disconnected(ctest_t *test) {
    struct app_status_place first = {test_title_height, test_width, test_bar_height};
    struct app_status_place second = {test_title_height + 12, test_width * 2, test_bar_height * 2};
    access_reset(&test_tree);
    CHECK(test, app_status_follow_access(&test_tree, app_status_waiting, first));
    const AccessNode *node = access_node(&test_tree, app_status_node_id);
    CHECK(test, node != NULL);
    CHECK_EQ_I64(test, node->top, first.top);
    CHECK_EQ_I64(test, node->width, first.width);
    CHECK_EQ_I64(test, node->height, first.height);
    CHECK(test, app_status_follow_access(&test_tree, app_status_waiting, second));
    node = access_node(&test_tree, app_status_node_id);
    CHECK(test, node != NULL);
    CHECK_EQ_I64(test, node->top, second.top);
    CHECK_EQ_I64(test, node->width, second.width);
    CHECK_EQ_I64(test, node->height, second.height);
    CHECK(test, !app_status_follow_access(&test_tree, app_status_waiting, second));
}

CTEST_SUITE("linux_app_status",
            {"status_state_for_each_transport_state", status_state_for_each_transport_state},
            {"access_node_changes_only_on_state_change", access_node_changes_only_on_state_change},
            {"access_node_reapplied_once_after_reset", access_node_reapplied_once_after_reset},
            {"chrome_atlas_resets_between_title_and_bar", chrome_atlas_resets_between_title_and_bar},
            {"the_title_and_the_page_draw_new_letters_in_one_frame", the_title_and_the_page_draw_new_letters_in_one_frame},
            {"a_title_with_too_many_letters_is_known", a_title_with_too_many_letters_is_known},
            {"a_title_at_the_limit_of_the_store_fits", a_title_at_the_limit_of_the_store_fits},
            {"single_chrome_atlas_fits_every_bar_string", single_chrome_atlas_fits_every_bar_string},
            {"status_wait_stays_bounded_while_disconnected", status_wait_stays_bounded_while_disconnected},
            {"access_node_follows_resize_while_disconnected", access_node_follows_resize_while_disconnected})
