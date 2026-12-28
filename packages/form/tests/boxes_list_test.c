#include "ctest/ctest.h"
#include "month_kit.h"

static void list_expect(ctest_t *test, bool condition) {
    CHECK(test, condition);
}

static void list_goes_on_from_the_chosen_day_as_with_signs(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_main(1, "2027-01-15", "Earlier");
    month_add_main(2, "2027-01-22", "Low Field");
    month_add_main(3, "2027-01-30", "Orchid Hall");
    month_attach_children();
    jui_engine_frame(&month_engine);
    uint32_t chosen = month_top_of("Low Field"), later = month_top_of("Orchid Hall");
    list_expect(test, chosen > 0 && later > chosen && !month_draw_contains("Earlier"));
    list_expect(test, month_draw_contains("Friday 22 January") && month_draw_contains("Saturday 30 January"));
    month_use_root();
    month_prop_number(month_days, 1);
    jui_engine_frame(&month_engine);
    list_expect(test, month_top_of("Low Field") < month_top_of("Orchid Hall") && !month_draw_contains("Earlier"));
}

static bool no_ellipsis(JuiBytes words) {
    for (uint32_t i = 0; i + 2 < words.length; i++) {
        if (words.bytes[i] == 0xE2 && words.bytes[i + 1] == 0x80 && words.bytes[i + 2] == 0xA6) {
            return false;
        }
    }
    return true;
}

static bool text_draws_fit(uint32_t room) {
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        if (draw->kind != jui_draw_text) {
            continue;
        }
        bool inside = sdk_left(draw->point) >= 0 && sdk_left(draw->point) + sdk_width(draw->size) <= room;
        if (!inside || !no_ellipsis(jui_frame_words(&month_engine.frame, draw))) {
            return false;
        }
    }
    return true;
}

static void large_text_box_list_keeps_words_whole(ctest_t *test) {
    month_start_calendar(320, 200);
    month_setup_root("2027-01-22", "2027-01", "2027-01-16");
    month_prop_number(month_days, 2);
    month_add_entry(1, (MonthEntry){"2027-01-22", "Lamplight Parade Gathering", "20:00", "Needs a yes", "warning", true, false});
    month_add_entry(2, (MonthEntry){"2027-01-23", "Other Day", "19:00", 0, 0, true, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    list_expect(test, month_draw_contains("Lamplight Parade Gathering"));
    list_expect(test, month_draw_contains("Needs a yes"));
    list_expect(test, month_draw_contains("Other Day"));
    list_expect(test, text_draws_fit(320));
    uint32_t entry = month_node_of(1);
    list_expect(test, entry != jui_row_none && sdk_height(month_engine.frame.size[entry]) > sdk_token(sdk_token_line_height_body));
}

static void no_line_stands_under_the_last_row(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_main(1, "2027-01-22", "Low Field");
    month_add_side(2, "2027-01-22", "Lamp Parade", 0);
    month_attach_children();
    jui_engine_frame(&month_engine);
    uint32_t row = month_node_of(2), lowest = 0;
    uint32_t bottom = sdk_top(month_engine.frame.point[row]) + sdk_height(month_engine.frame.size[row]);
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        lowest = draw->style == sdk_box_divider && sdk_top(draw->point) > lowest ? sdk_top(draw->point) : lowest;
    }
    list_expect(test, lowest > 0 && lowest < bottom);
}

CTEST_SUITE("boxes_list",
            { "list_goes_on_from_the_chosen_day_as_with_signs", list_goes_on_from_the_chosen_day_as_with_signs },
            { "large_text_box_list_keeps_words_whole", large_text_box_list_keeps_words_whole },
            { "no_line_stands_under_the_last_row", no_line_stands_under_the_last_row })
