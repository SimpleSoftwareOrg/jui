#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_pad,
    keys_catalog = 1,
    keys_hash = 0x5eed0002,
    pad_size = 60,
    key_backspace = records_key_named_base + records_named_backspace,
    typed_cap = 8
};

static JuiEngine engine;
static uint32_t typed[typed_cap];
static uint32_t typed_count;
static uint32_t keys;

static SdkSize pad_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(pad_size * 2, pad_size) : 0;
}

static void pad_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_field);
    sdk_focus(node, point, size);
    if (sdk_focused(node) != 0) {
        sdk_key_editor(node, sdk_editor_number);
    }
}

static uint32_t pad_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_text && typed_count < typed_cap && node != sdk_node_none) {
        typed[typed_count] = argument;
        typed_count++;
    }
    keys += kind == sdk_event_key && argument == sdk_key_backspace ? 1 : 0;
    return 1;
}

static const SdkComponent components[] = {{0, pad_measure, pad_paint, pad_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = keys_hash, .component_count = 1, .components = components};

static void screen(void) {
    static const uint32_t root[] = {slot_pad};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, keys_catalog, "https://example.org/keys.json", keys_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_pad, keys_catalog, 0);
    (void)jui_engine_register(&engine, &package);
    jui_engine_frame(&engine);
    typed_count = 0;
    keys = 0;
}

static void a_focused_key_editor_asks_for_the_number_keyboard(ctest_t *test) {
    screen();
    JuiEditState state;
    CHECK(test, !jui_frame_edit_state(&engine, &state));
    kit_click(&engine, 10, 10);
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_edit_state(&engine, &state));
    CHECK_EQ_U64(test, state.flags, sdk_editor_number);
    CHECK_EQ_U64(test, state.text.length, 0);
    CHECK_EQ_U64(test, state.caret.size, engine.frame.size[kit_node_of(&engine, slot_pad)]);
}

static void typing_reaches_the_node_one_key_at_a_time(ctest_t *test) {
    screen();
    kit_click(&engine, 10, 10);
    jui_engine_frame(&engine);
    kit_type(&engine, "12");
    kit_key(&engine, key_backspace, 0);
    CHECK_EQ_U64(test, typed_count, 2);
    CHECK_EQ_U64(test, typed[0], '1');
    CHECK_EQ_U64(test, typed[1], '2');
    CHECK_EQ_U64(test, keys, 1);
    JuiEditState state;
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_edit_state(&engine, &state));
    CHECK_EQ_U64(test, state.text.length, 0);
}

CTEST_SUITE("keys",
           { "a_focused_key_editor_asks_for_the_number_keyboard", a_focused_key_editor_asks_for_the_number_keyboard },
           { "typing_reaches_the_node_one_key_at_a_time", typing_reaches_the_node_one_key_at_a_time })
