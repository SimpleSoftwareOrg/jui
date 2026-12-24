#include <string.h>

#include "core/a11y/a11y.h"
#include "ctest/ctest.h"
#include "platform/linux/access/access.h"

static JuiEngine engine;
static JuiA11yMirror mirror;
static AccessTree tree;

static void add_node(uint32_t node, uint32_t parent, uint32_t row, SdkPoint point) {
    JuiFrame *frame = &engine.frame;
    frame->row[node] = row;
    frame->item[node] = UINT32_MAX;
    frame->parent[node] = parent;
    frame->point[node] = point;
    frame->size[node] = sdk_size(100, 20);
    frame->nodes = node + 1 > frame->nodes ? node + 1 : frame->nodes;
}

static void add_entry(uint32_t node, uint32_t role, const char *name) {
    JuiFrame *frame = &engine.frame;
    JuiA11y *entry = &frame->a11y[frame->a11y_count++];
    uint32_t length = (uint32_t)strlen(name);
    memcpy(frame->text + frame->text_used, name, length);
    *entry = (JuiA11y){node, role, 0, frame->text_used, length, frame->text_used + length, 0};
    frame->text_used += length;
}

static void screen(const char *label, bool with_box) {
    memset(&engine, 0, sizeof engine);
    engine.scale = 2048;
    engine.focus.row = UINT32_MAX;
    add_node(0, UINT32_MAX, 1, sdk_point(0, 0));
    add_node(1, 0, 2, sdk_point(10, 20));
    add_entry(0, sdk_role_group, "");
    add_entry(1, sdk_role_button, label);
    if (with_box) {
        add_node(2, 0, 3, sdk_point(10, 50));
        add_entry(2, sdk_role_checkbox, "Agree");
    }
    engine.frame.targets[0].node = 1;
    engine.frame.target_count = 1;
}

static bool mirror_into_tree(void) {
    uint32_t length = jui_a11y_update(&mirror, &engine);
    return length > 0 && access_apply(&tree, mirror.bytes, length);
}

static void first_update_fills_the_tree(ctest_t *test) {
    jui_a11y_reset(&mirror);
    access_reset(&tree);
    screen("Pay now", true);
    CHECK(test, mirror_into_tree());
    CHECK_EQ_U64(test, tree.count, 3);
    const AccessNode *button = access_named(&tree, "Pay now", false);
    CHECK(test, button != NULL && button->role == sdk_role_button);
    CHECK(test, button != NULL && button->left == 20 && button->top == 40 && button->width == 200 && button->height == 40);
    CHECK(test, button != NULL && access_node(&tree, button->parent) != NULL);
    CHECK(test, access_named(&tree, "Pay", true) == button);
    CHECK(test, access_named(&tree, "Pay", false) == NULL);
}

static void changes_and_removals_follow(ctest_t *test) {
    jui_a11y_reset(&mirror);
    access_reset(&tree);
    screen("Pay now", true);
    CHECK(test, mirror_into_tree());
    screen("Paid", false);
    CHECK(test, mirror_into_tree());
    CHECK_EQ_U64(test, tree.count, 2);
    CHECK(test, access_named(&tree, "Paid", false) != NULL);
    CHECK(test, access_named(&tree, "Agree", false) == NULL);
    CHECK_EQ_U64(test, tree.updates, 2);
}

static void focus_is_found(ctest_t *test) {
    jui_a11y_reset(&mirror);
    access_reset(&tree);
    screen("Pay now", true);
    engine.focus.row = 2;
    engine.focus.item = UINT32_MAX;
    CHECK(test, mirror_into_tree());
    const AccessNode *focused = access_focused(&tree);
    CHECK(test, focused != NULL && strcmp(access_name(&tree, focused), "Pay now") == 0);
}

static void add_row(uint32_t row, uint32_t column, uint32_t role, const char *name) {
    JuiFrame *frame = &engine.frame;
    JuiA11yRow *entry = &frame->a11y_rows.rows[frame->a11y_rows.count++];
    uint32_t length = (uint32_t)strlen(name);
    memcpy(frame->text + frame->text_used, name, length);
    *entry = (JuiA11yRow){row, 0, sdk_point(10, 50), sdk_size(100, 20), frame->text_used, {6, 900}, {column & UINT16_MAX, 3}, length & UINT16_MAX,
                          1,   column & UINT16_MAX, role & UINT8_MAX, 2};
    frame->text_used += length;
}

static void rows_carry_positions(ctest_t *test) {
    jui_a11y_reset(&mirror);
    access_reset(&tree);
    screen("Pay now", false);
    add_row(6, 0, sdk_role_treeitem, "Beans");
    add_row(6, 2, sdk_role_cell, "Latte");
    CHECK(test, mirror_into_tree());
    const AccessNode *item = access_named(&tree, "Beans", false);
    const AccessNode *cell = access_named(&tree, "Latte", false);
    CHECK(test, item != NULL && item->role == sdk_role_treeitem && (item->flags & sdk_a11y_positioned) != 0);
    CHECK(test, item != NULL && access_position(&tree, item, 0) == 6 && access_position(&tree, item, 1) == 900);
    CHECK(test, item != NULL && access_position(&tree, item, 4) == 2 && strcmp(access_value(&tree, item), "") == 0);
    CHECK(test, cell != NULL && access_position(&tree, cell, 2) == 2 && access_position(&tree, cell, 3) == 3);
    CHECK(test, cell != NULL && item != NULL && cell->parent == item->identity);
    CHECK(test, access_named(&tree, "Pay now", false) != NULL);
}

static void cut_updates_are_refused(ctest_t *test) {
    jui_a11y_reset(&mirror);
    access_reset(&tree);
    screen("Pay now", true);
    uint32_t length = jui_a11y_update(&mirror, &engine);
    CHECK(test, !access_apply(&tree, mirror.bytes, length - 8));
    CHECK(test, !access_apply(&tree, mirror.bytes, 2));
    CHECK_EQ_U64(test, tree.refused, 1);
}

enum { raw_words = 13, raw_text_bytes = 40960 };

static _Alignas(4) uint8_t raw[raw_words * 4 + raw_text_bytes * 2];
static char long_text[raw_text_bytes];

static uint32_t raw_entry(uint32_t identity, const char *name, const char *value) {
    uint32_t name_length = (uint32_t)strlen(name);
    uint32_t value_length = (uint32_t)strlen(value);
    uint32_t words[raw_words] = {1, identity, 0, identity, sdk_role_text, 0, 0, 0, 10, 10, name_length, value_length, 0};
    memcpy(raw, words, sizeof words);
    memcpy(raw + sizeof words, name, name_length);
    memcpy(raw + sizeof words + name_length, value, value_length);
    uint32_t text = (name_length + value_length + 3u) / 4u * 4u;
    memset(raw + sizeof words + name_length + value_length, 0, text - name_length - value_length);
    return (uint32_t)sizeof words + text;
}

static void text_survives_churn(ctest_t *test) {
    access_reset(&tree);
    CHECK(test, access_apply(&tree, raw, raw_entry(1, "Total", "12.50")));
    memset(long_text, 'x', 300);
    for (uint32_t round = 0; round < 400; round++) {
        long_text[0] = (char)('a' + round % 26);
        long_text[300] = 0;
        CHECK(test, access_apply(&tree, raw, raw_entry(2, long_text, "")));
    }
    CHECK_EQ_U64(test, tree.count, 2);
    CHECK_EQ_U64(test, tree.clipped, 0);
    const AccessNode *total = access_named(&tree, "Total", false);
    CHECK(test, total != NULL && strcmp(access_value(&tree, total), "12.50") == 0);
    CHECK(test, access_named(&tree, long_text, false) != NULL);
    CHECK(test, tree.text_used <= access_text_bytes);
}

static void long_text_is_clipped(ctest_t *test) {
    access_reset(&tree);
    CHECK(test, access_apply(&tree, raw, raw_entry(1, "Total", "12.50")));
    memset(long_text, 'y', raw_text_bytes - 1);
    long_text[raw_text_bytes - 1] = 0;
    CHECK(test, access_apply(&tree, raw, raw_entry(2, long_text, "value")));
    const AccessNode *clipped = access_node(&tree, 2);
    CHECK(test, clipped != NULL && clipped->name_length + clipped->value_length + 2 + 12 == access_text_bytes);
    CHECK(test, clipped != NULL && clipped->value_length == 0 && access_value(&tree, clipped)[0] == 0);
    CHECK(test, clipped != NULL && clipped->clipped);
    CHECK_EQ_U64(test, tree.clipped, 1);
    CHECK(test, !access_apply(&tree, raw, raw_entry(3, "More", "")));
    CHECK(test, access_apply(&tree, raw, raw_entry(2, "Short", "")));
    CHECK(test, access_apply(&tree, raw, raw_entry(3, "More", "")));
    CHECK(test, access_named(&tree, "More", false) != NULL && access_named(&tree, "Total", false) != NULL);
}

static void a_shortened_entry_is_marked(ctest_t *test) {
    jui_a11y_reset(&mirror);
    access_reset(&tree);
    screen("Pay now", false);
    engine.frame.a11y[1].flags = sdk_a11y_shortened;
    CHECK(test, mirror_into_tree());
    const AccessNode *button = access_named(&tree, "Pay now", false);
    CHECK(test, button != NULL && button->clipped);
    CHECK(test, button != NULL && (button->flags & sdk_a11y_shortened) != 0);
    CHECK_EQ_U64(test, tree.clipped, 1);
    engine.frame.a11y[1].flags = 0;
    CHECK(test, mirror_into_tree());
    button = access_named(&tree, "Pay now", false);
    CHECK(test, button != NULL && !button->clipped);
}

static void a_protected_field_is_known_until_it_goes(ctest_t *test) {
    jui_a11y_reset(&mirror);
    access_reset(&tree);
    screen("Password", false);
    CHECK(test, mirror_into_tree());
    CHECK(test, !access_protects(&tree));
    engine.frame.a11y[1].flags = sdk_a11y_protected;
    CHECK(test, mirror_into_tree());
    CHECK(test, access_protects(&tree));
    engine.frame.a11y[1].flags = 0;
    CHECK(test, mirror_into_tree());
    CHECK(test, !access_protects(&tree));
}

CTEST_SUITE("linux_access", {"first_update_fills_the_tree", first_update_fills_the_tree},
            {"changes_and_removals_follow", changes_and_removals_follow}, {"focus_is_found", focus_is_found},
            {"cut_updates_are_refused", cut_updates_are_refused}, {"text_survives_churn", text_survives_churn},
            {"long_text_is_clipped", long_text_is_clipped}, {"rows_carry_positions", rows_carry_positions},
            {"a_shortened_entry_is_marked", a_shortened_entry_is_marked},
            {"a_protected_field_is_known_until_it_goes", a_protected_field_is_known_until_it_goes})
