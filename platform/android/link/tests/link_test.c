#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "platform/android/link/link.h"
#include "platform/android/packages/packages.h"

enum { scratch_bytes = 1024, viewport_side = 480, unit_scale = 1024, tap_spot = 10, pointer_unit = 64 };

static const char button_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
    "\"action\":{\"event\":{\"name\":\"button\",\"context\":{\"variant\":\"primary\"}}}},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go\"}]}}\n";
static const char expected_action[] =
    "{\"version\":\"1.0\",\"action\":{\"name\":\"button\",\"surfaceId\":\"g\",\"sourceComponentId\":\"root\",\"timestamp\":";
static const char expected_context[] = "\"context\":{\"variant\":\"primary\"}}}\n";

static const char *const basic_names[jui_basic_kind_count] = {
    [jui_basic_text] = "Text",       [jui_basic_row] = "Row",         [jui_basic_column] = "Column",       [jui_basic_list] = "List",
    [jui_basic_card] = "Card",       [jui_basic_divider] = "Divider", [jui_basic_button] = "Button",       [jui_basic_text_field] = "TextField",
    [jui_basic_check_box] = "CheckBox", [jui_basic_icon] = "Icon",     [jui_basic_image] = "Image",     [jui_basic_slider] = "Slider",
    [jui_basic_date_time] = "DateTimeInput",
};
static const PackagesEntry app_entries[] = {{jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count}};
const PackagesList packages_of_app = {app_entries, 1};

static Protocol protocol;
static JuiEngine engine;
static PackagesProtocol linked;
static _Alignas(8) uint8_t scratch[scratch_bytes];
static _Alignas(8) uint8_t outbox[jui_outbox_bytes];

static uint32_t apply_all(void) {
    uint32_t length = 0;
    const uint8_t *bytes = protocol_records(&protocol, &length);
    uint32_t refused = 0;
    for (uint32_t offset = 0; offset < length;) {
        uint32_t size = records_check(bytes + offset, length - offset);
        JuiBytes record = {bytes + offset, size};
        refused += size == 0 || jui_engine_apply(&engine, record) != jui_apply_ok ? 1 : 0;
        offset += size == 0 ? length : size;
    }
    protocol_records_drained(&protocol, length);
    return refused;
}

static bool put(uint32_t kind, const void *body, uint32_t size) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    uint8_t *record = records_writer_start(&writer, kind, RECORDS_NONE);
    if (record == NULL) {
        return false;
    }
    memcpy(record + sizeof(RecordsHeader), (const uint8_t *)body + sizeof(RecordsHeader), size - sizeof(RecordsHeader));
    JuiBytes bytes = {scratch, records_writer_finish(&writer)};
    return bytes.length > 0 && jui_engine_apply(&engine, bytes) == jui_apply_ok;
}

static bool tap(void) {
    int32_t spot = tap_spot * pointer_unit;
    RecordsPointer pointer = {{0, 0, 0, 0}, 0, records_pointer_down, 0, spot, spot, 0, 0, 1, 0};
    bool down = put(records_kind_pointer, &pointer, sizeof pointer);
    pointer.phase = records_pointer_up;
    pointer.buttons = 0;
    return down && put(records_kind_pointer, &pointer, sizeof pointer);
}

static bool contains(const uint8_t *bytes, uint32_t length, const char *text) {
    size_t size = strlen(text);
    for (uint32_t i = 0; size <= length && i <= length - size; i++) {
        if (memcmp(bytes + i, text, size) == 0) {
            return true;
        }
    }
    return false;
}

static uint32_t tapped_outbox(ctest_t *test) {
    CHECK(test, packages_protocol(&packages_of_app, &linked));
    protocol_open(&protocol, &linked.config);
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, protocol_feed(&protocol, (const uint8_t *)button_surface, sizeof button_surface - 1), sizeof button_surface - 1);
    CHECK_EQ_U64(test, apply_all(), 0);
    RecordsViewport viewport = {{0, 0, 0, 0}, 0, viewport_side, viewport_side, unit_scale, 0};
    CHECK(test, put(records_kind_viewport, &viewport, sizeof viewport));
    jui_engine_frame(&engine);
    CHECK(test, tap());
    jui_engine_frame(&engine);
    JuiBytes bytes = jui_engine_outbox(&engine);
    memcpy(outbox, bytes.bytes, bytes.length);
    return bytes.length;
}

static void unwrapped_tap_reaches_the_agent(ctest_t *test) {
    uint32_t length = tapped_outbox(test);
    CHECK(test, length > 0);
    CHECK_EQ_U64(test, link_unwrap_all(outbox, length), 0);
    CHECK_EQ_U64(test, protocol_receive(&protocol, outbox, length), length);
    CHECK_EQ_U64(test, protocol.refused, 0);
    uint32_t size = 0;
    const uint8_t *json = protocol_json(&protocol, &size);
    CHECK(test, size > sizeof expected_action && memcmp(json, expected_action, sizeof expected_action - 1) == 0);
    CHECK(test, contains(json, size, expected_context));
}

static void unwrapping_twice_changes_nothing(ctest_t *test) {
    uint32_t length = tapped_outbox(test);
    CHECK_EQ_U64(test, link_unwrap_all(outbox, length), 0);
    CHECK_EQ_U64(test, link_unwrap_all(outbox, length), 0);
    RecordsAction action;
    memcpy(&action, outbox, sizeof action);
    CHECK(test, records_program_check(outbox + action.payload.offset, action.payload.length, true));
}

static void other_records_are_left_alone(ctest_t *test) {
    uint32_t length = tapped_outbox(test);
    RecordsHeader header;
    memcpy(&header, outbox, sizeof header);
    header.kind = records_kind_error;
    memcpy(outbox, &header, sizeof header);
    CHECK(test, !link_unwrap_event(outbox, length));
    CHECK(test, !link_unwrap_event(outbox, records_header_bytes));
    CHECK_EQ_U64(test, link_unwrap_all(outbox, records_header_bytes - 1), 0);
}

CTEST_SUITE("link", {"unwrapped_tap_reaches_the_agent", unwrapped_tap_reaches_the_agent},
            {"unwrapping_twice_changes_nothing", unwrapping_twice_changes_nothing},
            {"other_records_are_left_alone", other_records_are_left_alone})
