#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_title,
    slot_controls,
    slot_list,
    slot_note,
    slot_pay,
    slot_label,
    slot_agree,
    slot_item,
    item_count = 3,
    step_count = 4
};

typedef struct {
    const char *title;
    const char *items[item_count];
    const char *typed;
    const char *renamed;
} Script;

static const Script first_script = {"Till", {"A", "B", "C"}, "abc", "Q"};
static const Script second_script = {"Bar", {"X", "Y", "Z"}, "xyz", "R"};

static JuiEngine first;
static JuiEngine second;

static void put_controls(JuiEngine *engine) {
    static const uint32_t row[] = {slot_pay, slot_agree};
    static const uint32_t label[] = {slot_label};
    kit_component(engine, slot_agree, "agree", "CheckBox");
    kit_text(engine, slot_agree, "label", "Agree");
    kit_bound(engine, slot_agree, "value", "/agree");
    kit_component(engine, slot_note, "note", "TextField");
    kit_bound(engine, slot_note, "value", "/note");
    kit_component(engine, slot_controls, "controls", "Row");
    kit_children(engine, slot_controls, row, 2);
    kit_component(engine, slot_pay, "pay", "Button");
    kit_children(engine, slot_pay, label, 1);
    kit_action(engine, slot_pay, "pay", "/total");
    kit_component(engine, slot_label, "label", "Text");
    kit_text(engine, slot_label, "text", "Pay");
}

static void put_items(JuiEngine *engine, const Script *script) {
    static const char *const paths[] = {"/items/0/name", "/items/1/name", "/items/2/name"};
    kit_data_container(engine, "/items", records_value_array);
    for (uint32_t i = 0; i < item_count; i++) {
        kit_data_text(engine, paths[i], script->items[i]);
    }
}

static void build(JuiEngine *engine, const Script *script) {
    static const uint32_t root[] = {slot_title, slot_controls, slot_list, slot_note};
    jui_engine_init(engine);
    kit_create(engine);
    kit_viewport(engine, 400, 600);
    kit_component(engine, slot_title, "title", "Text");
    kit_text(engine, slot_title, "text", script->title);
    put_controls(engine);
    kit_component(engine, slot_list, "list", "List");
    kit_template(engine, slot_list, slot_item, "/items");
    kit_component(engine, slot_item, "item", "Text");
    kit_bound(engine, slot_item, "text", "name");
    kit_component(engine, slot_root, "root", "Column");
    kit_children(engine, slot_root, root, 4);
    put_items(engine, script);
}

static void act(JuiEngine *engine, const Script *script, uint32_t step) {
    if (step == 0) {
        build(engine, script);
    } else if (step == 1) {
        kit_click(engine, 70, 40);
    } else if (step == 2) {
        kit_click(engine, 20, 170);
        kit_type(engine, script->typed);
    } else {
        kit_data_text(engine, "/items/1/name", script->renamed);
    }
    jui_engine_frame(engine);
}

static void run_alone(JuiEngine *engine, const Script *script, uint64_t *digests) {
    for (uint32_t step = 0; step < step_count; step++) {
        act(engine, script, step);
        digests[step] = engine->frame.digest;
    }
}

static void alternate_frames_match_each_engine_alone(ctest_t *test) {
    uint64_t first_alone[step_count];
    uint64_t second_alone[step_count];
    run_alone(&first, &first_script, first_alone);
    run_alone(&second, &second_script, second_alone);
    for (uint32_t step = 0; step < step_count; step++) {
        act(&first, &first_script, step);
        CHECK_EQ_U64(test, first.frame.digest, first_alone[step]);
        act(&second, &second_script, step);
        CHECK_EQ_U64(test, second.frame.digest, second_alone[step]);
        CHECK(test, first.frame.digest != second.frame.digest);
    }
}

static JuiBytes note_of(const JuiEngine *engine) {
    static const char note[] = "/note";
    JuiBytes path = {(const uint8_t *)note, (uint32_t)strlen(note)};
    return jui_data_text(&engine->data, jui_data_find(&engine->data, jui_data_root(&engine->data, engine->surface), path));
}

static void each_engine_keeps_its_own_typing(ctest_t *test) {
    for (uint32_t step = 0; step < step_count; step++) {
        act(&first, &first_script, step);
        act(&second, &second_script, step);
    }
    CHECK(test, kit_text_is(note_of(&first), "abc"));
    CHECK(test, kit_text_is(note_of(&second), "xyz"));
}

static void an_sdk_call_without_a_context_traps(ctest_t *test) {
    jui_frame_enter(0);
    CHECK_TRAPS(test, sdk_child_count(0));
}

static void a_nested_call_restores_the_outer_engine(ctest_t *test) {
    jui_frame_enter(&first);
    JuiEngine *outer = jui_frame_call_open(&second);
    CHECK(test, outer == &first);
    JuiEngine *inner = jui_frame_call_open(&second);
    CHECK(test, inner == &second);
    jui_frame_call_close(inner);
    jui_frame_call_close(outer);
    CHECK(test, jui_frame_call_open(0) == &first);
}

CTEST_SUITE("engines",
            { "alternate_frames_match_each_engine_alone", alternate_frames_match_each_engine_alone },
            { "each_engine_keeps_its_own_typing", each_engine_keeps_its_own_typing },
            { "an_sdk_call_without_a_context_traps", an_sdk_call_without_a_context_traps },
            { "a_nested_call_restores_the_outer_engine", a_nested_call_restores_the_outer_engine })
