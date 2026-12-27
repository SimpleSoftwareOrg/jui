#include <stdio.h>

#include "ctest/ctest.h"
#include "month_kit.h"

enum {
    name_room = 32,
    month_count = 12,
    week_days = 7,
    wide_room = 390,
    tight_room = 120
};

static const char *const months[month_count] = {"January", "February", "March", "April", "May", "June",
                                                "July", "August", "September", "October", "November", "December"};
static const char *const weekdays[week_days] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};

static void open_month(uint32_t width, uint32_t scale, const char *month) {
    month_start_calendar(width, scale);
    month_setup_root("", month, 0);
    month_add_entry(1, (MonthEntry){"2027-03-01", "Doors", 0, 0, 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
}

static void every_month_has_its_whole_name(ctest_t *test) {
    char words[name_room];
    for (uint32_t month = 0; month < month_count; month++) {
        (void)snprintf(words, sizeof words, "2027-%02u", month + 1);
        open_month(390, 100, words);
        (void)snprintf(words, sizeof words, "%s 2027", months[month]);
        CHECK(test, month_draw_contains(words));
    }
}

static void every_weekday_has_its_whole_name(ctest_t *test) {
    char words[name_room];
    open_month(390, 100, "2027-02");
    for (uint32_t day = 0; day < week_days; day++) {
        (void)snprintf(words, sizeof words, "%s %u February", weekdays[day], day + 1);
        CHECK(test, month_cell_reads(1, day + 1, words));
    }
}

static void a_month_without_entries_keeps_its_shape(ctest_t *test) {
    open_month(390, 100, "2027-02");
    const JuiA11yRow *day = month_cell_at(1, 1);
    SdkSize with = day != 0 ? day->size : 0;
    month_start_calendar(390, 100);
    month_setup_root("", "2027-02", 0);
    month_prop_text(month_empty_text, "Nothing here");
    month_attach_children();
    jui_engine_frame(&month_engine);
    day = month_cell_at(1, 1);
    CHECK(test, with != 0 && day != 0 && day->size == with);
}

static uint32_t words_top(const char *day, uint32_t width) {
    month_start_calendar(width, 100);
    month_setup_root(day, "2027-05", 0);
    month_prop_text(month_empty_text, "None");
    month_attach_children();
    jui_engine_frame(&month_engine);
    return month_top_of("None");
}

static void a_long_heading_takes_a_second_line(ctest_t *test) {
    CHECK(test, words_top("2027-05-02", wide_room) > 0);
    CHECK_EQ_U64(test, words_top("2027-05-05", wide_room), words_top("2027-05-02", wide_room));
    uint32_t shorter = words_top("2027-05-02", tight_room);
    CHECK_EQ_U64(test, words_top("2027-05-05", tight_room), shorter + sdk_token(sdk_token_line_height_body));
}

CTEST_SUITE("entry_words",
            { "every_month_has_its_whole_name", every_month_has_its_whole_name },
            { "every_weekday_has_its_whole_name", every_weekday_has_its_whole_name },
            { "a_month_without_entries_keeps_its_shape", a_month_without_entries_keeps_its_shape },
            { "a_long_heading_takes_a_second_line", a_long_heading_takes_a_second_line })
