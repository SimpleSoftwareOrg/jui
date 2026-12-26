#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_editor,
    editor_catalog = 1,
    editor_hash = 0x5eed,
    editor_width = 200,
    editor_height = 30,
    key_a = 'a',
    limit = 4
};

typedef struct {
    const char *pasted;
    const char *stands;
} Reading;

static JuiEngine engine;
static uint32_t flags_now;
static uint32_t loss;

static SdkSize editor_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(editor_width, editor_height) : 0;
}

static void editor_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_draw(node, 0, point, sdk_style_body | sdk_text_one_line);
    sdk_text_editor(node, 0, flags_now);
    sdk_focus(node, point, size);
    loss = sdk_text_edit(node, 0, sdk_edit_loss, 0);
}

static uint32_t editor_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool typed = kind == sdk_event_text && sdk_text_edit(node, 0, sdk_edit_insert, argument) != sdk_node_none;
    return typed || kind == sdk_event_press ? 1 : 0;
}

static const SdkComponent components[] = {{0, editor_measure, editor_paint, editor_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = editor_hash, .component_count = 1, .components = components};

static void screen(uint32_t flags) {
    static const uint32_t root[] = {slot_editor};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, editor_catalog, "https://example.org/editor.json", editor_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_editor, editor_catalog, 0);
    kit_slot_bound(&engine, slot_editor, 0, "/text");
    kit_data_text(&engine, "/text", "7");
    flags_now = flags | sdk_editor_number | sdk_editor_decimal;
    uint32_t registered = jui_engine_register(&engine, &package);
    (void)registered;
    jui_engine_frame(&engine);
    kit_click(&engine, 2, 2);
    jui_engine_frame(&engine);
    kit_key(&engine, key_a, records_modifier_control);
}

static bool stands(const char *text, uint32_t wanted) {
    static const uint8_t path_text[] = "/text";
    JuiBytes path = {path_text, sizeof path_text - 1};
    jui_engine_frame(&engine);
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path);
    return found != jui_data_none && kit_text_is(jui_data_text(&engine.data, found), text) != 0 && loss == wanted;
}

static void type_signs(const char *text) {
    for (const char *sign = text; *sign != 0; sign++) {
        const char one[] = {*sign, 0};
        kit_type(&engine, one);
        jui_engine_frame(&engine);
    }
}

static void a_paste_with_one_clear_reading_is_that_number(ctest_t *test) {
    static const Reading readings[] = {
        {"12,5", "12.5"},         {"12.5", "12.5"},           {"1.234", "1.234"},           {"0,125", "0.125"},       {"1234,567", "1234.567"},
        {"12,50 \u20AC", "12.50"}, {"$1,234.50", "1234.50"},  {"1.234,50", "1234.50"},      {"1 234,5", "1234.5"},    {"1\u00A0234\u202F567,5", "1234567.5"},
        {"1.234.567", "1234567"}, {"-1.234,50", "-1234.50"},  {"\u22121,5", "-1.5"},        {"1,234.567", "1234.567"}, {"007", "007"},
    };
    for (uint32_t i = 0; i < sizeof readings / sizeof readings[0]; i++) {
        screen(0);
        kit_type(&engine, readings[i].pasted);
        CHECK(test, stands(readings[i].stands, sdk_loss_none));
    }
}

static void a_paste_without_one_leaves_the_old_value_and_says_so(ctest_t *test) {
    static const char *const refused[] = {"1/2", "1,234", "-1,234", "(5,00)", "12-5", "--5", "1e5", "12 50", "5\u20AC50", "1.23,5", "1234.567,8", "0.123,5",
                                          "1,234 567", "1.234,567.8", "1.234.56", ",.", "5 ,5", "12\u00BD"};
    for (uint32_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        screen(0);
        kit_type(&engine, refused[i]);
        CHECK(test, stands("7", sdk_loss_unread));
    }
}

static void a_very_long_number_is_refused_whole(ctest_t *test) {
    char digits[] = "1111111111111111111111111111111111111111111111111111111111111111111111";
    screen(0);
    kit_type(&engine, digits);
    CHECK(test, stands("7", sdk_loss_unread));
    digits[60] = 0;
    kit_type(&engine, digits);
    CHECK(test, stands(digits, sdk_loss_none));
}

static void a_refused_sign_joins_no_digits(ctest_t *test) {
    screen(0);
    type_signs("1/2");
    CHECK(test, stands("1", sdk_loss_unread));
    kit_type(&engine, "25");
    CHECK(test, stands("1", sdk_loss_unread));
    kit_key(&engine, key_a, records_modifier_control);
    type_signs("12,5 ");
    CHECK(test, stands("12.5", sdk_loss_none));
}

static void a_paste_past_the_limit_is_not_cut(ctest_t *test) {
    screen((uint32_t)limit << sdk_editor_limit_shift);
    kit_type(&engine, "12345");
    CHECK(test, stands("7", sdk_loss_unread));
    kit_type(&engine, "12,5");
    CHECK(test, stands("12.5", sdk_loss_none));
}

CTEST_SUITE("number",
            { "a_paste_with_one_clear_reading_is_that_number", a_paste_with_one_clear_reading_is_that_number },
            { "a_paste_without_one_leaves_the_old_value_and_says_so", a_paste_without_one_leaves_the_old_value_and_says_so },
            { "a_very_long_number_is_refused_whole", a_very_long_number_is_refused_whole },
            { "a_refused_sign_joins_no_digits", a_refused_sign_joins_no_digits },
            { "a_paste_past_the_limit_is_not_cut", a_paste_past_the_limit_is_not_cut })
