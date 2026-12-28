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

static uint32_t append_raw(uint32_t offset, uint32_t identity, uint32_t role, const char *name, const char *value, const char *description) {
    uint32_t name_length = (uint32_t)strlen(name);
    uint32_t value_length = (uint32_t)strlen(value);
    uint32_t description_length = (uint32_t)strlen(description);
    uint32_t words[raw_words - 1] = {identity, 0, identity, role, 0, 0, 0, 10, 10, name_length, value_length, description_length};
    memcpy(raw + offset, words, sizeof words);
    uint32_t start = offset + (uint32_t)sizeof words;
    memcpy(raw + start, name, name_length);
    memcpy(raw + start + name_length, value, value_length);
    memcpy(raw + start + name_length + value_length, description, description_length);
    uint32_t used = name_length + value_length + description_length;
    uint32_t text = (used + 3u) / 4u * 4u;
    memset(raw + start + used, 0, text - used);
    return start + text;
}

static uint32_t raw_node(uint32_t identity, uint32_t role, const char *name, const char *value, const char *description) {
    uint32_t count = 1;
    memcpy(raw, &count, sizeof count);
    return append_raw((uint32_t)sizeof count, identity, role, name, value, description);
}

static uint32_t raw_described(uint32_t identity, const char *name, const char *value, const char *description) {
    return raw_node(identity, sdk_role_text, name, value, description);
}

static uint32_t raw_entry(uint32_t identity, const char *name, const char *value) {
    return raw_described(identity, name, value, "");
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

static void add_description(uint32_t node, const char *text) {
    JuiFrame *frame = &engine.frame;
    uint32_t length = (uint32_t)strlen(text);
    memcpy(frame->text + frame->text_used, text, length);
    frame->descriptions[frame->description_count++] = (JuiDescription){.node = node, .offset = frame->text_used, .length = length};
    frame->text_used += length;
}

static void description_is_kept_changed_and_removed(ctest_t *test) {
    jui_a11y_reset(&mirror);
    access_reset(&tree);
    screen("Inbox", false);
    add_description(1, "3 unread");
    CHECK(test, mirror_into_tree());
    const AccessNode *button = access_named(&tree, "Inbox", false);
    CHECK(test, button != NULL && strcmp(access_description(&tree, button), "3 unread") == 0 && !button->clipped);
    screen("Inbox", false);
    add_description(1, "4 unread");
    CHECK(test, mirror_into_tree());
    button = access_named(&tree, "Inbox", false);
    CHECK(test, button != NULL && strcmp(access_description(&tree, button), "4 unread") == 0 && !button->clipped);
    screen("Inbox", false);
    CHECK(test, mirror_into_tree());
    button = access_named(&tree, "Inbox", false);
    CHECK(test, button != NULL && button->description_length == 0 && strcmp(access_description(&tree, button), "") == 0);
    access_reset(&tree);
    CHECK(test, access_apply(&tree, raw, raw_described(1, "Total", "12.50", "sum")));
    const AccessNode *total = access_node(&tree, 1);
    CHECK(test, total != NULL && strcmp(access_value(&tree, total), "12.50") == 0 && strcmp(access_description(&tree, total), "sum") == 0);
    memset(long_text, 'x', 300);
    for (uint32_t round = 0; round < 200; round++) {
        long_text[0] = (char)('a' + round % 26);
        long_text[300] = 0;
        CHECK(test, access_apply(&tree, raw, raw_described(2, long_text, "", "note")));
    }
    total = access_named(&tree, "Total", false);
    CHECK(test, total != NULL && strcmp(access_description(&tree, total), "sum") == 0);
    const AccessNode *other = access_node(&tree, 2);
    CHECK(test, other != NULL && strcmp(access_description(&tree, other), "note") == 0);
    memset(long_text, 'z', access_text_bytes - 16 - 2 - 4);
    long_text[access_text_bytes - 16 - 2 - 4] = 0;
    CHECK(test, access_apply(&tree, raw, raw_described(2, long_text, "v", "detail")));
    const AccessNode *clipped = access_node(&tree, 2);
    CHECK(test, clipped != NULL && !clipped->clipped && clipped->description_length == 2);
    CHECK(test, clipped != NULL && strcmp(access_description(&tree, clipped), "de") == 0);
    CHECK_EQ_U64(test, tree.clipped, 0);
    CHECK(test, access_apply(&tree, raw, raw_described(3, "More", "", "extra")));
    CHECK(test, access_named(&tree, "More", false) != NULL && access_node(&tree, 3)->description_length == 0);
    CHECK_EQ_U64(test, tree.clipped, 0);
    CHECK_EQ_U64(test, tree.refused, 0);
    CHECK(test, access_apply(&tree, raw, raw_described(2, "Short", "", "ok")));
    CHECK(test, access_apply(&tree, raw, raw_described(3, "More", "", "extra")));
    const AccessNode *kept_total = access_named(&tree, "Total", false);
    CHECK(test, kept_total != NULL && strcmp(access_value(&tree, kept_total), "12.50") == 0);
    CHECK(test, kept_total != NULL && strcmp(access_description(&tree, kept_total), "") == 0);
    CHECK(test, strcmp(access_description(&tree, access_named(&tree, "More", false)), "extra") == 0);
}

static void description_cut_keeps_whole_utf8(ctest_t *test) {
    const char letters[] = "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9";
    uint32_t rooms[] = {1, 7, 8, 20};
    uint32_t expected[] = {0, 6, 8, 20};
    for (uint32_t index = 0; index < sizeof rooms / sizeof rooms[0]; index++) {
        uint32_t room = rooms[index];
        uint32_t filler = access_text_bytes - room - 5u;
        access_reset(&tree);
        memset(long_text, 'f', filler);
        long_text[filler] = 0;
        CHECK(test, access_apply(&tree, raw, raw_described(1, long_text, "", "")));
        CHECK(test, access_apply(&tree, raw, raw_described(2, "", "", letters)));
        const AccessNode *node = access_node(&tree, 2);
        CHECK(test, node != NULL && !node->clipped);
        CHECK_EQ_U64(test, node != NULL ? node->description_length : UINT64_MAX, expected[index]);
        CHECK(test, node != NULL && memcmp(access_description(&tree, node), letters, expected[index]) == 0);
        CHECK_EQ_U64(test, tree.clipped, 0);
    }
}

static void value_whole_with_cut_description_is_not_clipped(ctest_t *test) {
    access_reset(&tree);
    memset(long_text, 'f', 3200);
    long_text[3200] = 0;
    for (uint32_t identity = 1; identity <= 10; identity++) {
        CHECK(test, access_apply(&tree, raw, raw_described(identity, long_text, "", "")));
    }
    memset(long_text, 'd', 2000);
    long_text[2000] = 0;
    CHECK(test, access_apply(&tree, raw, raw_node(11, sdk_role_textbox, "Amount", "12.50", long_text)));
    const AccessNode *field = access_node(&tree, 11);
    CHECK(test, field != NULL && strcmp(access_name(&tree, field), "Amount") == 0);
    CHECK(test, field != NULL && strcmp(access_value(&tree, field), "12.50") == 0);
    CHECK(test, field != NULL && field->description_length > 0 && field->description_length < 2000);
    CHECK(test, field != NULL && !field->clipped);
    CHECK_EQ_U64(test, tree.clipped, 0);
}

static void description_room_triggers_compaction(ctest_t *test) {
    access_reset(&tree);
    memset(long_text, 'f', access_text_bytes - 100);
    long_text[access_text_bytes - 100] = 0;
    CHECK(test, access_apply(&tree, raw, raw_described(1, long_text, "", "")));
    CHECK(test, access_apply(&tree, raw, raw_described(1, "a", "", "")));
    CHECK(test, tree.text_used > access_text_bytes - 100);
    memset(long_text, 'd', 200);
    long_text[200] = 0;
    CHECK(test, access_apply(&tree, raw, raw_described(2, "n", "", long_text)));
    const AccessNode *node = access_node(&tree, 2);
    CHECK(test, node != NULL && node->description_length == 200 && !node->clipped);
    CHECK(test, node != NULL && strcmp(access_description(&tree, node), long_text) == 0);
    CHECK_EQ_U64(test, tree.clipped, 0);
}

static void later_name_reclaims_kept_description(ctest_t *test) {
    access_reset(&tree);
    memset(long_text, 'f', 3200);
    long_text[3200] = 0;
    for (uint32_t identity = 1; identity <= 10; identity++) {
        CHECK(test, access_apply(&tree, raw, raw_described(identity, long_text, "", "")));
    }
    memset(long_text, 'd', 1000);
    long_text[1000] = 0;
    CHECK(test, access_apply(&tree, raw, raw_node(11, sdk_role_button, "Help", "", long_text)));
    CHECK(test, access_apply(&tree, raw, raw_node(12, sdk_role_button, "Pay", "", "")));
    const AccessNode *pay = access_named(&tree, "Pay", false);
    const AccessNode *help = access_named(&tree, "Help", false);
    CHECK(test, pay != NULL && strcmp(access_name(&tree, pay), "Pay") == 0);
    CHECK(test, help != NULL && help->description_length == 736 && access_description(&tree, help)[736] == 0);
    CHECK_EQ_U64(test, tree.count, 12);
    CHECK_EQ_U64(test, tree.refused, 0);
    CHECK_EQ_U64(test, tree.clipped, 0);
    CHECK(test, tree.text_used <= access_text_bytes);

    access_reset(&tree);
    const char letters[] = "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9";
    uint32_t filler = access_text_bytes - 13u;
    memset(long_text, 'f', filler);
    long_text[filler] = 0;
    CHECK(test, access_apply(&tree, raw, raw_described(1, long_text, "", letters)));
    CHECK(test, access_apply(&tree, raw, raw_node(2, sdk_role_button, "ab", "", "")));
    const AccessNode *first = access_node(&tree, 1);
    CHECK(test, access_named(&tree, "ab", false) != NULL);
    CHECK(test, first != NULL && first->description_length == 6 && strcmp(access_description(&tree, first), "\xc3\xa9\xc3\xa9\xc3\xa9") == 0);
    CHECK(test, access_apply(&tree, raw, raw_node(3, sdk_role_button, "c", "", "")));
    first = access_node(&tree, 1);
    CHECK(test, access_named(&tree, "c", false) != NULL);
    CHECK(test, first != NULL && first->description_length == 2 && strcmp(access_description(&tree, first), "\xc3\xa9") == 0);
    CHECK(test, access_apply(&tree, raw, raw_node(4, sdk_role_button, "d", "", "")));
    first = access_node(&tree, 1);
    CHECK(test, access_named(&tree, "d", false) != NULL);
    CHECK(test, first != NULL && first->description_length == 0 && strcmp(access_description(&tree, first), "") == 0);
    CHECK_EQ_U64(test, tree.refused, 0);
    CHECK_EQ_U64(test, tree.clipped, 0);

    access_reset(&tree);
    CHECK(test, access_apply(&tree, raw, raw_described(1, "Short", "", "sum")));
    uint32_t fill = access_text_bytes - 11u - 109u;
    memset(long_text, 'f', fill);
    long_text[fill] = 0;
    CHECK(test, access_apply(&tree, raw, raw_described(2, long_text, "", "")));
    memset(long_text, 'd', 100);
    long_text[100] = 0;
    CHECK(test, access_apply(&tree, raw, raw_node(3, sdk_role_button, "Help", "", long_text)));
    CHECK(test, access_apply(&tree, raw, raw_node(4, sdk_role_button, "Pay", "", "")));
    CHECK(test, access_named(&tree, "Pay", false) != NULL);
    CHECK(test, strcmp(access_description(&tree, access_named(&tree, "Short", false)), "sum") == 0);
    CHECK_EQ_U64(test, access_named(&tree, "Help", false)->description_length, 95);
    CHECK_EQ_U64(test, tree.refused, 0);
    CHECK_EQ_U64(test, tree.clipped, 0);
}

static void same_update_and_grown_name_reclaim_descriptions(ctest_t *test) {
    access_reset(&tree);
    memset(long_text, 'f', 32000);
    long_text[32000] = 0;
    CHECK(test, access_apply(&tree, raw, raw_described(1, long_text, "", "")));
    memset(long_text, 'd', 1000);
    long_text[1000] = 0;
    uint32_t count = 2;
    memcpy(raw, &count, sizeof count);
    uint32_t offset = append_raw((uint32_t)sizeof count, 2, sdk_role_button, "Help", "", long_text);
    offset = append_raw(offset, 3, sdk_role_button, "Pay", "", "");
    CHECK(test, access_apply(&tree, raw, offset));
    CHECK(test, access_named(&tree, "Pay", false) != NULL);
    CHECK(test, access_named(&tree, "Help", false) != NULL);
    CHECK_EQ_U64(test, access_named(&tree, "Help", false)->description_length, 754);
    CHECK_EQ_U64(test, tree.count, 3);
    CHECK_EQ_U64(test, tree.refused, 0);
    CHECK_EQ_U64(test, tree.clipped, 0);

    access_reset(&tree);
    CHECK(test, access_apply(&tree, raw, raw_node(1, sdk_role_button, "Hi", "", "")));
    memset(long_text, 'd', 1000);
    long_text[1000] = 0;
    CHECK(test, access_apply(&tree, raw, raw_node(2, sdk_role_button, "Help", "", long_text)));
    uint32_t filler = access_text_bytes - 4u - 1007u - 2u;
    memset(long_text, 'f', filler);
    long_text[filler] = 0;
    CHECK(test, access_apply(&tree, raw, raw_described(3, long_text, "", "")));
    CHECK(test, access_apply(&tree, raw, raw_node(1, sdk_role_button, "Hello world", "", "")));
    CHECK(test, access_named(&tree, "Hello world", false) != NULL);
    CHECK(test, access_named(&tree, "Help", false) != NULL);
    CHECK_EQ_U64(test, access_named(&tree, "Help", false)->description_length, 991);
    CHECK_EQ_U64(test, tree.count, 3);
    CHECK_EQ_U64(test, tree.refused, 0);
    CHECK_EQ_U64(test, tree.clipped, 0);
}

static void description_with_zero_or_one_byte_left_stays_in_store(ctest_t *test) {
    uint32_t lefts[] = {0, 1};
    for (uint32_t index = 0; index < sizeof lefts / sizeof lefts[0]; index++) {
        uint32_t left = lefts[index];
        uint32_t filler = access_text_bytes - 2u - left - 6u;
        access_reset(&tree);
        tree.text[access_text_bytes - 1u] = 'S';
        memset(long_text, 'f', filler);
        long_text[filler] = 0;
        CHECK(test, access_apply(&tree, raw, raw_described(1, long_text, "", "")));
        CHECK(test, access_apply(&tree, raw, raw_described(2, "ab", "cd", "detail")));
        const AccessNode *node = access_node(&tree, 2);
        CHECK(test, node != NULL && node->name_length == 2 && node->value_length == 2);
        CHECK(test, node != NULL && node->description_length == 0 && !node->clipped);
        CHECK(test, node != NULL && strcmp(access_name(&tree, node), "ab") == 0);
        CHECK(test, node != NULL && strcmp(access_value(&tree, node), "cd") == 0);
        CHECK(test, node != NULL && strcmp(access_description(&tree, node), "") == 0);
        CHECK_EQ_U64(test, tree.text_used, access_text_bytes - left);
        CHECK_EQ_U64(test, tree.refused, 0);
        CHECK_EQ_U64(test, tree.clipped, 0);
        if (left == 1u) {
            CHECK(test, tree.text[access_text_bytes - 1u] == 'S');
        }
    }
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
            {"description_is_kept_changed_and_removed", description_is_kept_changed_and_removed},
            {"description_cut_keeps_whole_utf8", description_cut_keeps_whole_utf8},
            {"value_whole_with_cut_description_is_not_clipped", value_whole_with_cut_description_is_not_clipped},
            {"description_room_triggers_compaction", description_room_triggers_compaction},
            {"later_name_reclaims_kept_description", later_name_reclaims_kept_description},
            {"same_update_and_grown_name_reclaim_descriptions", same_update_and_grown_name_reclaim_descriptions},
            {"description_with_zero_or_one_byte_left_stays_in_store", description_with_zero_or_one_byte_left_stays_in_store},
            {"a_protected_field_is_known_until_it_goes", a_protected_field_is_known_until_it_goes})
