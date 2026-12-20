#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_icon,
    slot_label,
    slot_button,
    slot_save,
    slot_save_text,
    slot_note
};

static JuiEngine engine;

static void put_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 200);
    kit_data_text(&engine, "/hint", "Closes the order");
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "X");
    kit_component(&engine, slot_button, "close", "Button");
    kit_child_at(&engine, slot_button, "child", slot_label);
    kit_accessibility(&engine, slot_button, "Close order", "/hint");
    kit_component(&engine, slot_icon, "icon", "Row");
    kit_accessibility(&engine, slot_icon, "Section end", "/none");
    kit_component(&engine, slot_root, "root", "Column");
    const uint32_t children[] = {slot_button, slot_icon};
    kit_children(&engine, slot_root, children, 2);
    jui_engine_frame(&engine);
}

static const JuiA11y *entry_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return &engine.frame.a11y[i];
        }
    }
    return 0;
}

static JuiBytes text_of(const JuiA11y *entry) {
    JuiBytes text = {engine.frame.text + entry->text_offset, entry->text_length};
    return text;
}

static void a_label_replaces_the_name(ctest_t *test) {
    put_screen();
    const JuiA11y *button = entry_of(slot_button);
    CHECK(test, button != 0);
    CHECK_EQ_U64(test, button->role, sdk_role_button);
    CHECK(test, kit_text_is(text_of(button), "Close order"));
    CHECK(test, (button->flags & sdk_a11y_live_polite) != 0);
}

static void a_label_names_a_silent_component(ctest_t *test) {
    put_screen();
    const JuiA11y *icon = entry_of(slot_icon);
    CHECK(test, icon != 0);
    CHECK_EQ_U64(test, icon->role, sdk_role_group);
    CHECK(test, kit_text_is(text_of(icon), "Section end"));
}

static void a_description_is_bound(ctest_t *test) {
    put_screen();
    uint32_t node = kit_node_of(&engine, slot_button);
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.description_count; i++) {
        const JuiDescription *description = &engine.frame.descriptions[i];
        JuiBytes text = {engine.frame.text + description->offset, description->length};
        found += description->node == node && kit_text_is(text, "Closes the order") ? 1 : 0;
    }
    CHECK_EQ_U64(test, found, 1);
}

static void a_button_is_named_by_its_content(ctest_t *test) {
    put_screen();
    kit_component(&engine, slot_save_text, "save_text", "Text");
    kit_text(&engine, slot_save_text, "text", "Save Changes");
    kit_component(&engine, slot_save, "save", "Button");
    kit_child_at(&engine, slot_save, "child", slot_save_text);
    kit_action(&engine, slot_save, "save", "");
    kit_component(&engine, slot_note, "note", "Text");
    kit_text(&engine, slot_note, "text", "Synced");
    const uint32_t children[] = {slot_save, slot_button, slot_icon, slot_note};
    kit_children(&engine, slot_root, children, 4);
    jui_engine_frame(&engine);
    const JuiA11y *save = entry_of(slot_save);
    CHECK(test, save != 0);
    CHECK_EQ_U64(test, save->role, sdk_role_button);
    CHECK(test, kit_text_is(text_of(save), "Save Changes"));
    CHECK(test, kit_text_is(text_of(entry_of(slot_button)), "Close order"));
}

CTEST_SUITE("accessibility",
            { "a_label_replaces_the_name", a_label_replaces_the_name },
            { "a_label_names_a_silent_component", a_label_names_a_silent_component },
            { "a_description_is_bound", a_description_is_bound },
            { "a_button_is_named_by_its_content", a_button_is_named_by_its_content })
