#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"
#include "protocol/protocol.h"

enum {
    input_bytes = 262144,
    width = 390,
    height = 600,
    decimal = 10,
    digit_room = 12,
    page_components = 1,
    half = 1000,
    lists = 2,
    list_nodes = 3,
    key_kinds = 9,
    letters = 26,
    row_step = 40,
    row_rounds = 400,
    column_items = 100
};

static JuiEngine engine;
static Protocol protocol;
static char input[input_bytes];
static uint32_t used;
static uint32_t core_refused;

static void put(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    if (used + length < sizeof input) {
        memcpy(input + used, text, length);
        used += length;
    }
}

static void put_number(uint32_t value) {
    char digits[digit_room] = {0};
    uint32_t place = digit_room - 1;
    do {
        place--;
        digits[place] = "0123456789"[value % decimal];
        value /= decimal;
    } while (value > 0);
    put(digits + place);
}

static void put_letters(uint32_t count) {
    static const char alphabet[] = "abcdefghijklmnopqrstuvwxyz";
    for (uint32_t i = 0; i < count; i++) {
        char one[] = {alphabet[i % letters], 0};
        put(one);
    }
}

static void hand_over(void) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&protocol, &length);
    for (uint32_t offset = 0; offset < length;) {
        JuiBytes record = {records + offset, records_check(records + offset, length - offset)};
        core_refused += jui_engine_apply(&engine, record) == jui_apply_ok ? 0 : 1;
        offset += record.length;
    }
    protocol_records_drained(&protocol, length);
    protocol_json(&protocol, &length);
    protocol_json_drained(&protocol, length);
}

static bool taken(void) {
    uint32_t errors = protocol.errors;
    uint32_t done = 0;
    while (done < used) {
        done += protocol_feed(&protocol, (const uint8_t *)input + done, used - done);
        hand_over();
    }
    used = 0;
    return protocol.errors == errors;
}

static void page(void) {
    ProtocolConfig config = protocol_config_default();
    put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"");
    put(config.catalogs[0]->catalog_id);
    put("\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Page\"}]}}\n");
    taken();
}

static void start(void) {
    ProtocolConfig config = protocol_config_default();
    used = 0;
    core_refused = 0;
    jui_engine_init(&engine);
    kit_viewport(&engine, width, height);
    protocol_open(&protocol, &config);
    page();
}

static void open_value(const char *path) {
    put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"");
    put(path);
    put("\",\"value\":");
}

static bool values(const char *path, const char *item, uint32_t count) {
    open_value(path);
    for (uint32_t i = 0; i < count; i++) {
        put(i == 0 ? "[" : ",");
        put(item);
    }
    put("]}}\n");
    return taken();
}

static bool text_at(const char *path, uint32_t length) {
    open_value(path);
    put("\"");
    put_letters(length);
    put("\"}}\n");
    return taken();
}

static bool line_shown(void) {
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    return engine.notice_height > 0;
}

static void every_value_told_fits(ctest_t *test) {
    start();
    CHECK(test, values("/rows", "1", half) && values("/more", "null", records_cap_data_node - list_nodes - half));
    CHECK_EQ_U64(test, jui_data_nodes_used(&engine.data), records_cap_data_node);
    CHECK(test, values("/more", "true", records_cap_data_node - list_nodes - half) && text_at("/rows/3", 1));
    CHECK_EQ_U64(test, core_refused, 0);
    CHECK(test, !line_shown());
    CHECK(test, !text_at("/one", 1));
    CHECK_EQ_U64(test, core_refused, 0);
    CHECK_EQ_U64(test, jui_data_nodes_used(&engine.data), records_cap_data_node);
}

static bool row_at(uint32_t round) {
    char path[] = "/rows/a";
    path[sizeof path - lists] = "abcdefghijklmnopqrstuvwxyz"[round % letters];
    open_value(path);
    put("{\"");
    for (uint32_t key = 1; key <= key_kinds; key++) {
        put_letters(key);
        put("\":\"");
        put_letters((round * key_kinds + key) % row_step);
        put(key == key_kinds ? "\"" : "\",\"");
    }
    put("}}}\n");
    return taken();
}

static void bytes_of_every_length_agree(ctest_t *test) {
    uint32_t refused = 0;
    start();
    for (uint32_t length = 7000; length < 7004; length++) {
        CHECK(test, text_at("/large", length));
    }
    CHECK(test, text_at("/larger", 7999) && text_at("/largest", 7998));
    for (uint32_t round = 0; round < row_rounds; round++) {
        refused += row_at(round) ? 0 : 1;
    }
    CHECK(test, refused > 0 && refused < row_rounds);
    CHECK_EQ_U64(test, core_refused, 0);
}

static bool components(uint32_t count) {
    put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Page\"}");
    for (uint32_t i = page_components; i < count; i++) {
        put(",{\"id\":\"c");
        put_number(i);
        put("\",\"component\":\"Text\",\"text\":\"T\"}");
    }
    put("]}}\n");
    return taken();
}

static void every_component_told_fits(ctest_t *test) {
    start();
    CHECK(test, components(records_cap_component_row) && components(records_cap_component_row));
    CHECK_EQ_U64(test, engine.tables.used, records_cap_component_row);
    CHECK(test, !components(records_cap_component_row + 1));
    CHECK_EQ_U64(test, core_refused, 0);
}

static bool column_of(const char *children) {
    put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[");
    put("{\"id\":\"c1\",\"component\":\"Column\",\"children\":[");
    put(children);
    put("]}]}}\n");
    return taken();
}

static void a_child_not_sent_yet_counts(ctest_t *test) {
    start();
    CHECK(test, components(records_cap_component_row - lists));
    CHECK(test, column_of("\"l1\",\"l2\""));
    CHECK_EQ_U64(test, engine.tables.used, records_cap_component_row);
    CHECK(test, !column_of("\"l3\""));
    CHECK_EQ_U64(test, core_refused, 0);
}

static void the_page_says_that_rows_are_missing(ctest_t *test) {
    start();
    CHECK(test, values("/rows", "1", column_items) && !line_shown());
    CHECK(test, !values("/rows", "\"twenty letters or so\"", half * lists));
    CHECK_EQ_U64(test, jui_data_nodes_used(&engine.data), column_items + lists);
    CHECK(test, line_shown());
    CHECK(test, text_at("/status", 1) && line_shown());
    CHECK(test, values("/rows", "2", column_items) && !line_shown());
    CHECK_EQ_U64(test, core_refused, 0);
}

static void the_line_goes_when_the_rows_are_given_up(ctest_t *test) {
    start();
    CHECK(test, !values("/rows", "\"twenty letters or so\"", half * lists) && line_shown());
    put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/rows\",\"value\":null}}\n");
    CHECK(test, taken() && !line_shown());
    CHECK_EQ_U64(test, core_refused, 0);
}

static void a_page_without_components_says_it_too(ctest_t *test) {
    start();
    put("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n");
    put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"");
    put(protocol_config_default().catalogs[0]->catalog_id);
    put("\"}}\n");
    CHECK(test, taken() && !line_shown());
    CHECK(test, !components(records_cap_component_row + 1) && line_shown());
    CHECK_EQ_U64(test, engine.frame.nodes, 0);
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 1);
    CHECK(test, engine.frame.draw_count > 0);
    CHECK(test, components(2) && !line_shown());
}

static void a_new_page_does_not_say_it_for_the_old_one(ctest_t *test) {
    start();
    CHECK(test, !values("/rows", "\"twenty letters or so\"", half * lists) && line_shown());
    put("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n");
    CHECK(test, taken());
    page();
    CHECK(test, !line_shown());
    CHECK(test, values("/rows", "1", column_items) && !line_shown());
    CHECK_EQ_U64(test, core_refused, 0);
}

CTEST_SUITE("told_limits",
            {"every_value_told_fits", every_value_told_fits},
            {"bytes_of_every_length_agree", bytes_of_every_length_agree},
            {"every_component_told_fits", every_component_told_fits},
            {"a_child_not_sent_yet_counts", a_child_not_sent_yet_counts},
            {"the_page_says_that_rows_are_missing", the_page_says_that_rows_are_missing},
            {"the_line_goes_when_the_rows_are_given_up", the_line_goes_when_the_rows_are_given_up},
            {"a_page_without_components_says_it_too", a_page_without_components_says_it_too},
            {"a_new_page_does_not_say_it_for_the_old_one", a_new_page_does_not_say_it_for_the_old_one})
