#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "protocol/protocol.h"

enum {
    input_bytes = 32768,
    wide = 1000,
    tall = 900,
    narrow = 390,
    low = 200,
    pickers = 6,
    options = 40,
    options_told = 32,
    in_first_chip = 20,
    key_tab = records_key_named_base + records_named_tab,
    key_down = records_key_named_base + records_named_arrow_down,
    key_enter = records_key_named_base + records_named_enter,
    click_us = 80000
};

static JuiEngine engine;
static Protocol protocol;
static char input[input_bytes];
static uint32_t used;

static void put(const char *text) {
    int32_t length = snprintf(input + used, sizeof input - used, "%s", text);
    used += length > 0 ? (uint32_t)length : 0;
}

static void put_numbered(const char *before, uint32_t number, const char *after) {
    int32_t length = snprintf(input + used, sizeof input - used, "%s%u%s", before, number, after);
    used += length > 0 ? (uint32_t)length : 0;
}

static void put_picker(uint32_t index) {
    put_numbered(",{\"id\":\"p", index, "\",\"component\":\"ChoicePicker\",\"variant\":\"multipleSelection\",\"displayStyle\":\"chips\",");
    put_numbered("\"value\":{\"@path\":\"/p", index, "\"},\"options\":[");
    for (uint32_t i = 0; i < options; i++) {
        put_numbered(i == 0 ? "{\"label\":\"" : ",{\"label\":\"", i, "\",");
        put_numbered("\"value\":\"", i, "\"}");
    }
    put("]}");
}

static void hand_over(void) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&protocol, &length);
    for (uint32_t offset = 0; offset < length;) {
        JuiBytes record = {records + offset, records_check(records + offset, length - offset)};
        (void)jui_engine_apply(&engine, record);
        offset += record.length;
    }
    protocol_records_drained(&protocol, length);
}

static bool start(uint32_t width, uint32_t height) {
    ProtocolConfig config = protocol_config_default();
    used = 0;
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    protocol_open(&protocol, &config);
    put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"");
    put(config.catalogs[0]->catalog_id);
    put("\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[");
    for (uint32_t i = 0; i < pickers; i++) {
        put_numbered(i == 0 ? "\"p" : ",\"p", i, "\"");
    }
    put("]}");
    for (uint32_t i = 0; i < pickers; i++) {
        put_picker(i);
    }
    put("]}}\n");
    uint32_t fed = protocol_feed(&protocol, (const uint8_t *)input, used);
    hand_over();
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    return fed == used && protocol.errors == 0;
}

static uint32_t picker_node(uint32_t index) {
    return engine.frame.first[0] + index;
}

static uint32_t told(uint32_t index, uint32_t flags) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &engine.frame.a11y_rows.rows[i];
        count += entry->node == picker_node(index) && (entry->flags & flags) == flags ? 1 : 0;
    }
    return count;
}

static void check_told(ctest_t *test, const uint32_t *counts) {
    for (uint32_t i = 0; i < pickers; i++) {
        CHECK_EQ_U64(test, told(i, 0), counts[i]);
    }
}

static void press_key(uint32_t usage, uint32_t modifiers) {
    kit_key(&engine, usage, modifiers);
    jui_engine_frame(&engine);
}

static void only_the_agent_hears_that_parts_are_left_out(ctest_t *test) {
    CHECK(test, start(wide, tall));
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, jui_a11y_row_cap);
    check_told(test, (const uint32_t[]){options, options, options, options, options_told, 0});
    CHECK(test, (engine.frame.losses & 1U << jui_limit_parts) != 0);
    CHECK_EQ_U64(test, engine.notice_height, 0);
}

static void the_control_with_the_focus_is_told_whole(ctest_t *test) {
    CHECK(test, start(wide, tall));
    press_key(key_tab, records_modifier_shift);
    check_told(test, (const uint32_t[]){options, options, options, options_told, 0, options});
    press_key(key_down, 0);
    press_key(key_enter, 0);
    CHECK_EQ_U64(test, told(pickers - 1, sdk_a11y_active | sdk_a11y_checked), 1);
    press_key(key_tab, records_modifier_shift);
    check_told(test, (const uint32_t[]){options, options, options, options_told, options, 0});
}

static void a_part_that_is_not_told_is_still_pressed(ctest_t *test) {
    CHECK(test, start(wide, tall));
    SdkPoint point = engine.frame.point[picker_node(pickers - 1)];
    CHECK_EQ_U64(test, told(pickers - 1, 0), 0);
    kit_click(&engine, sdk_left(point) + in_first_chip, sdk_top(point) + in_first_chip);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, told(pickers - 1, sdk_a11y_checked), 1);
}

static void parts_out_of_view_share_what_is_left(ctest_t *test) {
    CHECK(test, start(narrow, low));
    CHECK_EQ_U64(test, engine.frame.a11y_rows.unseen, jui_a11y_row_unseen_cap);
    CHECK_EQ_U64(test, told(pickers - 1, 0), 0);
    uint32_t in_view = engine.frame.a11y_rows.count - jui_a11y_row_unseen_cap;
    CHECK(test, in_view > 0 && in_view < jui_a11y_row_unseen_cap);
    kit_scroll(&engine, in_first_chip, in_first_chip, wide * wide);
    jui_engine_frame(&engine);
    CHECK(test, told(pickers - 1, 0) > 0);
    CHECK_EQ_U64(test, engine.frame.losses & 1U << jui_limit_parts, 0);
}

static bool start_json(const char *json, uint32_t width, uint32_t height) {
    ProtocolConfig config = protocol_config_default();
    used = 0;
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    protocol_open(&protocol, &config);
    put(json);
    uint32_t fed = protocol_feed(&protocol, (const uint8_t *)input, used);
    hand_over();
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    return fed == used && protocol.errors == 0;
}

static bool has_data_text(const char *path, const char *wanted) {
    JuiBytes key = {(const uint8_t *)path, (uint32_t)strlen(path)};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), key);
    JuiBytes actual = jui_data_text(&engine.data, found);
    uint32_t length = (uint32_t)strlen(wanted);
    return actual.length == length && memcmp(actual.bytes, wanted, length) == 0;
}

static bool row_active_at(uint32_t node, uint32_t place) {
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &engine.frame.a11y_rows.rows[i];
        if (entry->node == node && entry->down[0] == place) {
            return (entry->flags & sdk_a11y_active) != 0;
        }
    }
    return false;
}

static void click_row(uint32_t node, uint32_t place, uint64_t time) {
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &engine.frame.a11y_rows.rows[i];
        if (entry->node == node && entry->down[0] == place) {
            uint32_t left = sdk_left(entry->point) + sdk_width(entry->size) / 2;
            uint32_t top = sdk_top(entry->point) + sdk_height(entry->size) / 2;
            kit_pointer_at(&engine, records_pointer_down, (KitPlace){left, top, time});
            kit_pointer_at(&engine, records_pointer_up, (KitPlace){left, top, time + click_us});
            jui_engine_frame(&engine);
            return;
        }
    }
}

static void two_options_with_the_same_words_keep_their_place(ctest_t *test) {
    static const char page[] =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
        "\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"same\",\"tea\"]},"
        "{\"id\":\"same\",\"component\":\"ChoicePicker\",\"variant\":\"mutuallyExclusive\",\"value\":{\"@path\":\"/same\"},"
        "\"options\":[{\"label\":\"Same\",\"value\":\"same\"},{\"label\":\"Same\",\"value\":\"same\"}]},"
        "{\"id\":\"tea\",\"component\":\"ChoicePicker\",\"variant\":\"mutuallyExclusive\",\"value\":{\"@path\":\"/tea\"},"
        "\"options\":[{\"label\":\"Tea\",\"value\":\"green\"},{\"label\":\"Tea\",\"value\":\"black\"}]}]}}\n";
    CHECK(test, start_json(page, narrow, tall));
    CHECK(test, engine.frame.a11y_rows.rows[0].row != engine.frame.a11y_rows.rows[1].row);
    click_row(picker_node(0), 2, 1000000);
    CHECK(test, !row_active_at(picker_node(0), 1) && row_active_at(picker_node(0), 2));
    click_row(picker_node(1), 2, 2000000);
    CHECK(test, has_data_text("/tea/0", "black"));
}

CTEST_SUITE("parts_told",
            {"only_the_agent_hears_that_parts_are_left_out", only_the_agent_hears_that_parts_are_left_out},
            {"the_control_with_the_focus_is_told_whole", the_control_with_the_focus_is_told_whole},
            {"a_part_that_is_not_told_is_still_pressed", a_part_that_is_not_told_is_still_pressed},
            {"parts_out_of_view_share_what_is_left", parts_out_of_view_share_what_is_left},
            {"two_options_with_the_same_words_keep_their_place", two_options_with_the_same_words_keep_their_place})
