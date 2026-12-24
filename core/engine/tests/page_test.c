#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    slot_list,
    slot_held,
    slot_words,
    stack_catalog = 1,
    stack_hash = 0x5147,
    view_width = 300,
    tall = 2000,
    least_moved = 4,
    sizes = 3,
    many_lines = 100,
    record_bytes = 256
};

static JuiEngine engine;
static uint8_t buffer[record_bytes];

static SdkSize stack_measure(SdkNode node, SdkSize max) {
    uint32_t height = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height += sdk_height(sdk_child_size(sdk_child(node, i)));
    }
    return sdk_size(sdk_width(max), height);
}

static void stack_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkSize child = sdk_child_size(sdk_child(node, i));
        sdk_place(sdk_child(node, i), sdk_point(sdk_left(point), top), sdk_size(sdk_width(size), sdk_height(child)));
        top += sdk_height(child);
    }
}

static const SdkComponent stack_components[] = {{0, stack_measure, stack_paint, 0, 0}};
static const SdkPackage stack = {.abi_hash = sdk_abi_hash, .catalog_hash = stack_hash, .component_count = 1, .components = stack_components};

static uint32_t device_pixels(uint32_t length, uint32_t scale) {
    return (length * scale + jui_scale_unit - 1) / jui_scale_unit;
}

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void stack_root(void) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, record_bytes, 1);
    RecordsComponent *record = records_writer_start(&writer, records_kind_component, 0);
    record->surface = kit_surface;
    record->component = slot_root;
    record->catalog = stack_catalog;
    record->type = 0;
    record->component_id = records_writer_tail(&writer, "root", 4);
    apply(&writer);
}

static void window(uint32_t height, uint32_t scale) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, record_bytes, 1);
    RecordsViewport *record = records_writer_start(&writer, records_kind_viewport, 0);
    record->width = device_pixels(view_width, scale);
    record->height = device_pixels(height, scale);
    record->scale = scale;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void stack_screen(uint32_t text_scale) {
    static const uint32_t children[] = {slot_first, slot_second};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_catalog(&engine, stack_catalog, "https://example.org/stack.json", stack_hash);
    (void)jui_engine_register(&engine, &stack);
    (void)jui_host_preferences(records_scheme_light, 0, records_motion_full, text_scale);
    stack_root();
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_first, "first", "Text");
    kit_text(&engine, slot_first, "text", "Every table of the evening, and who waits for one");
    kit_component(&engine, slot_second, "second", "Text");
    kit_text(&engine, slot_second, "text", "The last line of the page");
}

static uint32_t height_of(uint32_t slot) {
    return sdk_height(engine.frame.size[kit_node_of(&engine, slot)]);
}

static uint32_t limit(void) {
    return engine.frame.scroll_count > 0 ? jui_scroll_limit(&engine.frame.scrolls[0]) : 0;
}

static void a_few_pixels_too_high_do_not_scroll(ctest_t *test) {
    static const uint32_t texts[sizes] = {100, 130, 200};
    static const uint32_t scales[] = {jui_scale_unit, jui_scale_unit * 21 / 8};
    for (uint32_t i = 0; i < sizes * 2; i++) {
        stack_screen(texts[i % sizes]);
        window(tall, scales[i / sizes]);
        uint32_t natural = height_of(slot_first) + height_of(slot_second);
        CHECK(test, natural > least_moved);
        for (uint32_t over = 0; over < least_moved; over++) {
            window(natural - over, scales[i / sizes]);
            CHECK_EQ_U64(test, sdk_height(engine.viewport), natural - over);
            CHECK_EQ_U64(test, limit(), 0);
        }
        window(natural - least_moved, scales[i / sizes]);
        CHECK_EQ_U64(test, limit(), least_moved);
    }
    (void)jui_host_preferences(records_scheme_light, 0, records_motion_full, texts[0]);
}

static void weigh(uint32_t slot) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, record_bytes, 1);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = kit_surface;
    record->component = slot;
    record->key = sdk_slot_weight;
    record->value = records_value_number;
    record->number = 1;
    apply(&writer);
}

static void lists_and_a_page(uint32_t lists) {
    static uint32_t children[jui_scroll_cap + 1];
    static uint32_t lines[many_lines];
    for (uint32_t i = 0; i < lists; i++) {
        children[i] = slot_list;
    }
    for (uint32_t i = 0; i < many_lines; i++) {
        lines[i] = slot_words;
    }
    children[lists] = slot_held;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, tall);
    kit_catalog(&engine, stack_catalog, "https://example.org/stack.json", stack_hash);
    (void)jui_engine_register(&engine, &stack);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, lists + 1);
    kit_component(&engine, slot_list, "list", "List");
    kit_children(&engine, slot_list, lines, 1);
    kit_component(&engine, slot_words, "words", "Text");
    kit_text(&engine, slot_words, "text", "Table");
    kit_typed(&engine, slot_held, stack_catalog, 0);
    kit_children(&engine, slot_held, lines, many_lines);
    weigh(slot_held);
    jui_engine_frame(&engine);
}

static uint32_t moved_whole(uint32_t *node) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.scroll_count; i++) {
        *node = engine.frame.scrolls[i].whole != 0 ? engine.frame.scrolls[i].node : *node;
        count += engine.frame.scrolls[i].whole != 0 ? 1 : 0;
    }
    return count;
}

static void a_page_without_a_place_in_the_table_marks_no_other(ctest_t *test) {
    uint32_t node = jui_row_none;
    lists_and_a_page(jui_scroll_cap - 1);
    CHECK_EQ_U64(test, engine.frame.scroll_count, jui_scroll_cap);
    CHECK_EQ_U64(test, moved_whole(&node), 1);
    CHECK_EQ_U64(test, node, kit_node_of(&engine, slot_held));
    lists_and_a_page(jui_scroll_cap);
    CHECK_EQ_U64(test, engine.frame.scroll_count, jui_scroll_cap);
    CHECK_EQ_U64(test, moved_whole(&node), 0);
}

CTEST_SUITE("page",
            { "a_few_pixels_too_high_do_not_scroll", a_few_pixels_too_high_do_not_scroll },
            { "a_page_without_a_place_in_the_table_marks_no_other", a_page_without_a_place_in_the_table_marks_no_other })
