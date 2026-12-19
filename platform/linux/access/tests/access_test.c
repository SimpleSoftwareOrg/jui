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
    CHECK(test, focused != NULL && strcmp(focused->name, "Pay now") == 0);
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

CTEST_SUITE("linux_access", {"first_update_fills_the_tree", first_update_fills_the_tree},
            {"changes_and_removals_follow", changes_and_removals_follow}, {"focus_is_found", focus_is_found},
            {"cut_updates_are_refused", cut_updates_are_refused})
