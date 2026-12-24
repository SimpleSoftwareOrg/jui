#include "ctest/ctest.h"
#include "packages/log/log.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"
#include "scene.h"

enum {
    tall_wide = 1024,
    tall_narrow = 560,
    tall_height = 2400,
    log_diff_lines = 6,
    patch_lines = 110,
    patch_line_bytes = 72,
    trim_lines = 80,
    trim_line_bytes = 102,
    trim_first_extra = 6,
    full_page = 85,
    full_page_first_extra = 50,
    brim_first_bytes = 8,
    brim_line_bytes = 104,
    brim_lines = 59,
    brim_empty_lines = 130,
    brim_top = 60,
    log_follow_property = 1,
    log_text_limit = 6144,
    wheel_step = 22,
    long_line_bytes = 102,
    short_line_bytes = 12,
    side_steps = 60,
    full_view = 20
};


static bool text_is(JuiBytes text, const char *expected) {
    uint32_t length = (uint32_t)strlen(expected);
    return text.length == length && memcmp(text.bytes, expected, length) == 0;
}

static const JuiDraw *draw_of(const char *text) {
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_text && text_is(jui_engine_draw_text(&engine, draw), text)) {
            return draw;
        }
    }
    return 0;
}

static uint32_t style_of(const char *text) {
    const JuiDraw *draw = draw_of(text);
    return draw != 0 ? draw->style & sdk_pack_mask : UINT32_MAX;
}

static const char six_lines[] = "+added\0-removed\0#hash\0 plain\0letter\0\0";

static void paint_six_lines(bool body_font, bool diff) {
    scene_log_view(body_font, diff);
    scene_failures += scene_append(six_lines, sizeof six_lines - 1, log_diff_lines) != jui_apply_ok ? 1 : 0;
    jui_engine_frame(&engine);
}

static void the_descriptor_has_the_view(ctest_t *test) {
    const SdkPackage *package = log_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, log_components);
    CHECK(test, package->components[0].measure != 0 && package->components[0].paint != 0 && package->components[0].event != 0);
    CHECK_EQ_U64(test, package->function_count, 0);
}

static void the_core_binds_log_to_its_catalog(ctest_t *test) {
    announce(log_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, log_package()), jui_package_ok);
    CHECK(test, engine.packages[log_slot] == log_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(log_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, log_package()), jui_package_catalog);
    CHECK(test, engine.packages[log_slot] == 0);
}

static void diff_lines_take_the_added_and_removed_styles(ctest_t *test) {
    paint_six_lines(false, true);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, style_of("+added"), sdk_style_added);
    CHECK_EQ_U64(test, style_of("-removed"), sdk_style_removed);
    CHECK_EQ_U64(test, style_of("#hash"), sdk_style_code);
    CHECK_EQ_U64(test, style_of(" plain"), sdk_style_code);
    CHECK_EQ_U64(test, style_of("letter"), sdk_style_code);
    CHECK(test, draw_of("") == 0);
}

static void diff_false_keeps_the_code_style(ctest_t *test) {
    paint_six_lines(false, false);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, style_of("+added"), sdk_style_code);
    CHECK_EQ_U64(test, style_of("-removed"), sdk_style_code);
    CHECK_EQ_U64(test, style_of("#hash"), sdk_style_code);
    CHECK_EQ_U64(test, style_of(" plain"), sdk_style_code);
    CHECK_EQ_U64(test, style_of("letter"), sdk_style_code);
    CHECK(test, draw_of("") == 0);
}

static void body_font_with_diff_keeps_the_body_style(ctest_t *test) {
    paint_six_lines(true, true);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, style_of("+added"), sdk_style_body);
    CHECK_EQ_U64(test, style_of("-removed"), sdk_style_body);
    CHECK_EQ_U64(test, style_of("#hash"), sdk_style_body);
    CHECK_EQ_U64(test, style_of(" plain"), sdk_style_body);
    CHECK_EQ_U64(test, style_of("letter"), sdk_style_body);
    CHECK(test, draw_of("") == 0);
}

static void the_accessible_row_text_keeps_the_sign(ctest_t *test) {
    paint_six_lines(false, true);
    CHECK_EQ_U64(test, scene_failures, 0);
    const JuiFrame *frame = &engine.frame;
    CHECK_EQ_U64(test, frame->a11y_rows.count, log_diff_lines);
    static const char *const expected[] = {"+added", "-removed", "#hash", " plain", "letter", ""};
    for (uint32_t index = 0; index < log_diff_lines && index < frame->a11y_rows.count; index++) {
        const JuiA11yRow *row = &frame->a11y_rows.rows[index];
        JuiBytes text = {frame->text + row->text_offset, row->text_length};
        CHECK(test, text_is(text, expected[index]));
    }
}

static void append_numbered_lines(uint32_t count, uint32_t length, uint32_t first_extra) {
    static char line[256];
    for (uint32_t i = 0; i < count; i++) {
        uint32_t size = i == 0 ? length + first_extra : length;
        memset(line, 'x', size);
        line[0] = '+';
        line[1] = (char)('0' + (i / 100) % 10);
        line[2] = (char)('0' + (i / 10) % 10);
        line[3] = (char)('0' + i % 10);
        line[size] = 0;
        scene_failures += scene_append(line, size + 1, 1) != jui_apply_ok ? 1 : 0;
    }
}

static void scene_tall_log(uint32_t width, uint32_t height, uint32_t count, uint32_t length) {
    scene_log_view(false, false);
    scene_viewport_size(width, height);
    scene_property_number(log_component_slot, sdk_slot_weight, 1);
    scene_property_text(log_component_slot, log_follow_property, "false");
    append_numbered_lines(count, length, length == trim_line_bytes ? trim_first_extra : 0);
    jui_engine_frame(&engine);
    scene_key(records_named_tab);
    jui_engine_frame(&engine);
}

static const JuiA11yRow *text_row(void) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        if (frame->a11y_rows.rows[i].role == sdk_role_text) {
            return &frame->a11y_rows.rows[i];
        }
    }
    return 0;
}

static void check_list_range(ctest_t *test, uint32_t *first, uint32_t *last, uint32_t *rows) {
    const JuiFrame *frame = &engine.frame;
    uint32_t found = 0;
    const JuiA11yRow *previous = 0;
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *row = &frame->a11y_rows.rows[i];
        if (row->role != sdk_role_listitem) {
            continue;
        }
        uint32_t index = row->position[0] - 1;
        if (found == 0) {
            *first = index;
        } else {
            CHECK_EQ_U64(test, index, previous->position[0]);
        }
        *last = index;
        previous = row;
        found++;
    }
    *rows = found;
}

static uint32_t body_text_bytes(void) {
    const JuiFrame *frame = &engine.frame;
    uint32_t bytes = 0;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->kind == jui_draw_text && !text_is(jui_engine_draw_text(&engine, draw), "Jump to end")) {
            bytes += draw->text_length;
        }
    }
    return bytes;
}

static void check_more_row(ctest_t *test, const char *expected, uint32_t expected_rows) {
    const JuiFrame *frame = &engine.frame;
    uint32_t first = 0;
    uint32_t last = 0;
    uint32_t rows = 0;
    check_list_range(test, &first, &last, &rows);
    CHECK_EQ_U64(test, rows, expected_rows);
    CHECK(test, body_text_bytes() <= log_text_limit);
    const JuiA11yRow *note = text_row();
    CHECK(test, note != 0);
    if (note != 0 && rows > 0) {
        JuiBytes text = {frame->text + note->text_offset, note->text_length};
        CHECK(test, text_is(text, expected));
        const JuiA11yRow *bottom = &frame->a11y_rows.rows[rows - 1];
        CHECK_EQ_U64(test, sdk_top(note->point), sdk_top(bottom->point) + sdk_height(bottom->size));
    }
}

static void tall_window_shows_more_lines_that_fit(ctest_t *test) {
    scene_tall_log(tall_wide, tall_height, patch_lines, patch_line_bytes);
    CHECK_EQ_U64(test, scene_failures, 0);
    check_more_row(test, "25 more lines below", 85);
}

static void a_narrow_window_shows_as_many_lines(ctest_t *test) {
    scene_tall_log(tall_narrow, tall_height, patch_lines, patch_line_bytes);
    CHECK_EQ_U64(test, scene_failures, 0);
    check_more_row(test, "25 more lines below", 85);
}

static void no_more_lines_at_end_or_when_area_is_full(ctest_t *test) {
    scene_tall_log(tall_wide, tall_height, patch_lines, patch_line_bytes);
    scene_key(records_named_end);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK(test, text_row() == 0);
    scene_tall_log(tall_wide, view_height, patch_lines, patch_line_bytes);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK(test, text_row() == 0);
}

static void more_lines_bytes_count_in_the_limit(ctest_t *test) {
    scene_tall_log(tall_wide, tall_height, trim_lines, trim_line_bytes);
    CHECK_EQ_U64(test, scene_failures, 0);
    check_more_row(test, "21 more lines below", 59);
}

static void mark_seen(bool *seen, uint32_t first, uint32_t last) {
    for (uint32_t i = first; i <= last; i++) {
        seen[i] = true;
    }
}

static void step_view(bool back, bool wheel) {
    if (wheel) {
        scene_scroll(back ? -wheel_step : wheel_step);
    } else {
        scene_key(back ? records_named_page_up : records_named_page_down);
    }
}

static void check_all_seen(ctest_t *test, uint32_t count, const bool *seen) {
    for (uint32_t i = 0; i < count; i++) {
        CHECK(test, seen[i]);
    }
}

static void walk(ctest_t *test, uint32_t count, bool back, bool wheel) {
    bool seen[patch_lines];
    uint32_t first = 0;
    uint32_t last = 0;
    uint32_t rows = 0;
    uint32_t previous = back ? count : 0;
    memset(seen, 0, sizeof seen);
    for (uint32_t i = 0; i < count; i++) {
        check_list_range(test, &first, &last, &rows);
        CHECK(test, i == 0 || (back ? last + 1 >= previous : first <= previous + 1));
        mark_seen(seen, first, last);
        previous = back ? first : last;
        if (back ? first == 0 : last + 1 >= count) {
            break;
        }
        step_view(back, wheel);
        jui_engine_frame(&engine);
    }
    check_all_seen(test, count, seen);
}

static void check_walk(ctest_t *test, uint32_t count, bool wheel) {
    walk(test, count, false, wheel);
    if (!wheel) {
        CHECK(test, text_row() == 0);
    }
    walk(test, count, true, wheel);
}

static void page_and_wheel_reach_every_line(ctest_t *test) {
    scene_tall_log(tall_narrow, tall_height, patch_lines, patch_line_bytes);
    check_walk(test, patch_lines, false);
    scene_key(records_named_home);
    jui_engine_frame(&engine);
    check_walk(test, patch_lines, true);
    scene_key(records_named_end);
    jui_engine_frame(&engine);
    CHECK(test, text_row() == 0);
}

static void page_keys_reach_every_line_when_trimmed(ctest_t *test) {
    scene_tall_log(tall_wide, tall_height, trim_lines, trim_line_bytes);
    check_walk(test, trim_lines, false);
}

static void append_empty_lines(void) {
    for (uint32_t i = 0; i < brim_empty_lines; i++) {
        scene_failures += scene_append("", 1, 1) != jui_apply_ok ? 1 : 0;
    }
}

static void page_up_to_the_first_line_skips_none(ctest_t *test) {
    scene_tall_log(tall_narrow, tall_height, 0, patch_line_bytes);
    append_numbered_lines(full_page, patch_line_bytes, full_page_first_extra);
    append_empty_lines();
    jui_engine_frame(&engine);
    scene_key(records_named_home);
    jui_engine_frame(&engine);
    for (uint32_t i = 0; i < full_page; i++) {
        scene_scroll(wheel_step);
        jui_engine_frame(&engine);
    }
    uint32_t first = 0;
    uint32_t last = 0;
    uint32_t rows = 0;
    check_list_range(test, &first, &last, &rows);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, first, full_page);
    scene_key(records_named_page_up);
    jui_engine_frame(&engine);
    check_list_range(test, &first, &last, &rows);
    CHECK(test, last + 1 >= full_page);
    scene_key(records_named_page_up);
    jui_engine_frame(&engine);
    check_list_range(test, &first, &last, &rows);
    CHECK_EQ_U64(test, first, 0);
}

static void page_up_takes_a_full_page_that_only_empty_lines_follow(ctest_t *test) {
    scene_tall_log(tall_wide, tall_height, 0, brim_line_bytes);
    append_numbered_lines(1, brim_first_bytes, 0);
    append_numbered_lines(brim_lines, brim_line_bytes, 0);
    append_empty_lines();
    jui_engine_frame(&engine);
    scene_key(records_named_home);
    jui_engine_frame(&engine);
    for (uint32_t i = 0; i < brim_top; i++) {
        scene_scroll(wheel_step);
        jui_engine_frame(&engine);
    }
    uint32_t first = 0;
    uint32_t last = 0;
    uint32_t rows = 0;
    check_list_range(test, &first, &last, &rows);
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, first, brim_top);
    scene_key(records_named_page_up);
    jui_engine_frame(&engine);
    check_list_range(test, &first, &last, &rows);
    CHECK_EQ_U64(test, first, 0);
}

static bool all_slid(uint32_t slid) {
    bool same = true;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        bool line = draw->kind == jui_draw_text && draw->text_length >= short_line_bytes;
        same = same && (!line || draw->style >> sdk_pack_shift == slid);
    }
    return same;
}

static uint32_t slid_of_first(void) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_text) {
            return engine.frame.draws[i].style >> sdk_pack_shift;
        }
    }
    return UINT32_MAX;
}

static uint32_t widest_draw(void) {
    uint32_t widest = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        widest = draw->kind == jui_draw_text && sdk_width(draw->size) > widest ? sdk_width(draw->size) : widest;
    }
    return widest;
}

static uint32_t press_sideways(uint32_t key, uint32_t steps) {
    for (uint32_t i = 0; i < steps; i++) {
        scene_key(key);
        jui_engine_frame(&engine);
    }
    return slid_of_first();
}

static void scene_long_lines(void) {
    scene_tall_log(view_width, view_height, 2, long_line_bytes);
    append_numbered_lines(1, short_line_bytes, 0);
    jui_engine_frame(&engine);
}

static void the_arrow_keys_move_all_lines_to_the_end_of_the_longest(ctest_t *test) {
    scene_long_lines();
    CHECK_EQ_U64(test, slid_of_first(), 0);
    uint32_t step = press_sideways(records_named_arrow_right, 1);
    CHECK(test, step > 0 && all_slid(step));
    uint32_t end = press_sideways(records_named_arrow_right, side_steps);
    CHECK(test, all_slid(end));
    CHECK_EQ_U64(test, end, widest_draw() - (view_width - sdk_left(engine.frame.draws[1].point) * 2));
    CHECK_EQ_U64(test, press_sideways(records_named_arrow_right, 1), end);
    CHECK_EQ_U64(test, press_sideways(records_named_arrow_left, side_steps), 0);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void new_lines_keep_the_side_position(ctest_t *test) {
    scene_long_lines();
    (void)press_sideways(records_named_end, 1);
    uint32_t side = press_sideways(records_named_arrow_right, 2);
    append_numbered_lines(full_view, long_line_bytes, 0);
    jui_engine_frame(&engine);
    CHECK(test, side > 0 && all_slid(side));
    CHECK(test, slid_of_first() == side);
}

static void a_log_of_short_lines_stays(ctest_t *test) {
    scene_tall_log(view_width, view_height, 2, short_line_bytes);
    CHECK_EQ_U64(test, press_sideways(records_named_arrow_right, 2), 0);
}

CTEST_SUITE("log",
            { "the_arrow_keys_move_all_lines_to_the_end_of_the_longest", the_arrow_keys_move_all_lines_to_the_end_of_the_longest },
            { "new_lines_keep_the_side_position", new_lines_keep_the_side_position },
            { "a_log_of_short_lines_stays", a_log_of_short_lines_stays },
            { "the_descriptor_has_the_view", the_descriptor_has_the_view },
            { "the_core_binds_log_to_its_catalog", the_core_binds_log_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "diff_lines_take_the_added_and_removed_styles", diff_lines_take_the_added_and_removed_styles },
            { "diff_false_keeps_the_code_style", diff_false_keeps_the_code_style },
            { "body_font_with_diff_keeps_the_body_style", body_font_with_diff_keeps_the_body_style },
            { "the_accessible_row_text_keeps_the_sign", the_accessible_row_text_keeps_the_sign },
            { "tall_window_shows_more_lines_that_fit", tall_window_shows_more_lines_that_fit },
            { "a_narrow_window_shows_as_many_lines", a_narrow_window_shows_as_many_lines },
            { "no_more_lines_at_end_or_when_area_is_full", no_more_lines_at_end_or_when_area_is_full },
            { "more_lines_bytes_count_in_the_limit", more_lines_bytes_count_in_the_limit },
            { "page_and_wheel_reach_every_line", page_and_wheel_reach_every_line },
            { "page_keys_reach_every_line_when_trimmed", page_keys_reach_every_line_when_trimmed },
            { "page_up_to_the_first_line_skips_none", page_up_to_the_first_line_skips_none },
            { "page_up_takes_a_full_page_that_only_empty_lines_follow",
              page_up_takes_a_full_page_that_only_empty_lines_follow })
