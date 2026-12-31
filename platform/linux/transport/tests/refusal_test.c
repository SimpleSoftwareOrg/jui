#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "platform/native/driver/driver.h"
#include "protocol/protocol.h"
#include "theme/theme_axes.h"

enum {
    message_bytes = 40960,
    root_row = 1,
    accepted_children = jui_row_cap - root_row,
    overflow_children = jui_row_cap,
    refused_children = 2100,
    receive_rounds = 8,
    window_bytes = 256,
    window_width = 400,
    window_height = 300,
    window_scale = 1024
};

static const char head[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"wide\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"wide\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[";
static const char tail[] = "]},{\"id\":\"c0\",\"component\":\"Text\",\"text\":\"first\"}]}}\n";

static const char *const basic_names[jui_basic_kind_count] = {
    [jui_basic_text] = "Text",       [jui_basic_row] = "Row",         [jui_basic_column] = "Column",       [jui_basic_list] = "List",
    [jui_basic_card] = "Card",       [jui_basic_divider] = "Divider", [jui_basic_button] = "Button",       [jui_basic_text_field] = "TextField",
    [jui_basic_check_box] = "CheckBox", [jui_basic_icon] = "Icon",     [jui_basic_image] = "Image",     [jui_basic_slider] = "Slider",
    [jui_basic_date_time] = "DateTimeInput",
};
static const PackagesEntry app_entries[] = {{jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL}};
static const PackagesList app_list = {app_entries, 1};
static const DriverTheme material = {JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};

static Protocol protocol;
static PackagesProtocol linked;
static char message[message_bytes];

static uint32_t wide_message(uint32_t children, bool repeat) {
    uint32_t used = (uint32_t)(sizeof head - 1u);
    memcpy(message, head, used);
    for (uint32_t child = 0; child < children; child++) {
        uint32_t slot = repeat ? 0u : child;
        int written = snprintf(message + used, sizeof message - used, child == 0 ? "\"c%u\"" : ",\"c%u\"", slot);
        used += written > 0 ? (uint32_t)written : 0u;
    }
    memcpy(message + used, tail, sizeof tail - 1u);
    return used + (uint32_t)(sizeof tail - 1u);
}

static void drain_records(void) {
    uint32_t size = 0;
    const uint8_t *records = protocol_records(&protocol, &size);
    protocol_records_drained(&protocol, driver_records(records, size));
}

static void open_window(void) {
    static uint64_t bytes[window_bytes / sizeof(uint64_t)];
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)bytes, sizeof bytes, 0);
    RecordsViewport *record = records_writer_start(&writer, records_kind_viewport, RECORDS_NONE);
    *record = (RecordsViewport){record->header, 0, window_width, window_height, window_scale, 0};
    uint32_t length = records_writer_finish(&writer);
    driver_input((const uint8_t *)bytes, length);
}

static bool show_wide(uint32_t children, bool repeat) {
    if (!packages_protocol(&app_list, &linked) || !driver_start(&app_list, material)) {
        return false;
    }
    protocol_open(&protocol, &linked.config);
    uint32_t length = wide_message(children, repeat);
    uint32_t fed = 0;
    for (uint32_t round = 0; fed < length && round < length; round++) {
        fed += protocol_feed(&protocol, (const uint8_t *)message + fed, length - fed);
        drain_records();
    }
    protocol_finish(&protocol);
    drain_records();
    return fed == length;
}

static void hand_on(void) {
    for (uint32_t round = 0; round < receive_rounds; round++) {
        JuiBytes bytes = driver_outgoing();
        if (bytes.length == 0) {
            return;
        }
        driver_sent(protocol_receive(&protocol, bytes.bytes, bytes.length));
    }
}

static bool agent_got(const char *text) {
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&protocol, &length);
    uint32_t needle = (uint32_t)strlen(text);
    for (uint32_t place = 0; place + needle <= length; place++) {
        if (memcmp(json + place, text, needle) == 0) {
            return true;
        }
    }
    return false;
}

static void children_within_the_core_cap_are_kept(ctest_t *test) {
    CHECK(test, show_wide(accepted_children, false));
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK_EQ_U64(test, driver_report().refused, 0);
    hand_on();
    CHECK(test, !agent_got("\"error\""));
}

static void agent_got_the_limit(ctest_t *test) {
    CHECK(test, agent_got("\"code\":\"VALIDATION_FAILED\""));
    CHECK(test, agent_got("\"surfaceId\":\"wide\""));
    CHECK(test, agent_got("at most 512 components"));
    CHECK(test, !agent_got("The renderer refused"));
}

static void children_past_the_row_cap_leave_tables_unchanged(ctest_t *test) {
    CHECK(test, show_wide(overflow_children, false));
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK_EQ_U64(test, driver_report().refused, 0);
    open_window();
    driver_frame();
    uint32_t access_length = 0;
    CHECK(test, driver_access(&access_length) != NULL && access_length > 0);
    CHECK_EQ_U64(test, driver_report().nodes, 1);
    hand_on();
    agent_got_the_limit(test);
    CHECK_EQ_U64(test, driver_outgoing().length, 0);
}

static void many_distinct_children_hit_the_component_cap(ctest_t *test) {
    CHECK(test, show_wide(refused_children, false));
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK_EQ_U64(test, driver_report().refused, 0);
    hand_on();
    agent_got_the_limit(test);
    CHECK_EQ_U64(test, driver_outgoing().length, 0);
}

static void repeated_children_past_the_list_cap_reach_the_agent_as_an_error(ctest_t *test) {
    CHECK(test, show_wide(refused_children, true));
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK_EQ_U64(test, driver_report().refused, 1);
    CHECK_EQ_U64(test, driver_report().refused_kind, records_kind_children);
    hand_on();
    CHECK(test, agent_got("\"code\":\"VALIDATION_FAILED\""));
    CHECK(test, agent_got("\"surfaceId\":\"wide\""));
    CHECK(test, agent_got("The renderer refused a children record"));
    CHECK_EQ_U64(test, driver_outgoing().length, 0);
}

CTEST_SUITE("refusal", {"children_within_the_core_cap_are_kept", children_within_the_core_cap_are_kept},
            {"children_past_the_row_cap_leave_tables_unchanged", children_past_the_row_cap_leave_tables_unchanged},
            {"many_distinct_children_hit_the_component_cap", many_distinct_children_hit_the_component_cap},
            {"repeated_children_past_the_list_cap_reach_the_agent_as_an_error", repeated_children_past_the_list_cap_reach_the_agent_as_an_error})
