#include <string.h>

#include "conformance/tests/runner/nodes.h"
#include "rt/conv.h"

enum { decimal_base = 10, row_digits_cap = 6, role_count = 26, checked_flag = 2 };

static const char *const role_names[role_count] = {"none", "text", "button", "group", "img", "checkbox", "textbox", "list", "listitem",
                                                    "separator", "status", "alert", "dialog", "tablist", "tab", "tabpanel", "menu",
                                                    "menuitem", "navigation", "heading", "link", "radio", "switch", "slider",
                                                    "progressbar", "tooltip"};

static bool rows_on;

static VTree *tree_of(void) {
    return &runner.model.tree;
}

void runner_rows_open(const ConformanceCase *test_case) {
    rows_on = test_case->expected != NULL;
    if (rows_on) {
        nodes_begin();
    }
}

void runner_rows_settle(void) {
    if (rows_on) {
        nodes_settle();
    }
}

void runner_rows_close(void) {
    if (rows_on) {
        nodes_end();
    }
    rows_on = false;
}

static uint32_t split_row(VText ident, VText *base) {
    uint32_t cut = ident.length;
    while (cut > 0 && ident.bytes[cut - 1] >= '0' && ident.bytes[cut - 1] <= '9') {
        cut--;
    }
    uint32_t item = 0;
    bool fits = cut > 1 && cut < ident.length && ident.length - cut <= row_digits_cap && ident.bytes[cut - 1] == '_';
    for (uint32_t i = cut; fits && i < ident.length; i++) {
        item = item * decimal_base + (uint32_t)(ident.bytes[i] - '0');
    }
    base->bytes = ident.bytes;
    base->length = fits ? cut - 1 : 0;
    return item;
}

static uint32_t row_node(VText ident) {
    VText base;
    uint32_t item = split_row(ident, &base);
    const NodeFrame *frame = nodes_frame();
    for (uint32_t node = 0; rows_on && base.length > 0 && node < frame->count; node++) {
        uint32_t named = vtree_member(tree_of(), nodes_model(node), vtree_cstring("id"));
        if (frame->shots[node].item == item && named != 0 && vtree_same_text(vtree_text(tree_of(), named), base)) {
            return node + 1;
        }
    }
    return 0;
}

static bool row_holds(uint32_t node, uint32_t member) {
    uint32_t value = 0;
    bool read = nodes_value(node, vtree_key(tree_of(), member), &value) == outcome_pass;
    return read && (vtree_equal(tree_of(), value, member) || runner_same_text(value, member));
}

uint32_t runner_match_row(const ConformanceComponent *expected) {
    uint32_t found = row_node(vtree_cstring(expected->ident));
    if (found == 0) {
        return runner_fail("missing component ", expected->ident);
    }
    uint32_t wanted = vtree_parse(tree_of(), (const uint8_t *)expected->properties, conv_at_most_u32(strlen(expected->properties)));
    uint32_t outcome = wanted == 0 ? runner_fail("cannot read the expected properties of ", expected->ident) : outcome_pass;
    for (uint32_t member = tree_of()->first[wanted]; outcome == outcome_pass && member != 0; member = tree_of()->next[member]) {
        outcome = row_holds(found - 1, member) ? outcome_pass : runner_fail("property mismatch on row ", expected->ident);
    }
    vtree_release(tree_of(), wanted);
    return outcome;
}

static uint32_t plain_node(VText ident) {
    const NodeFrame *frame = nodes_frame();
    for (uint32_t node = 0; node < frame->count; node++) {
        uint32_t named = vtree_member(tree_of(), nodes_model(node), vtree_cstring("id"));
        if (named != 0 && vtree_same_text(vtree_text(tree_of(), named), ident)) {
            return node + 1;
        }
    }
    return 0;
}

static bool core_holds(uint32_t role, uint32_t flags, VText label, uint32_t member) {
    VTree *tree = tree_of();
    VText key = vtree_key(tree, member);
    if (vtree_same_text(key, vtree_cstring("label"))) {
        return vtree_same_text(label, vtree_text(tree, member));
    }
    if (vtree_same_text(key, vtree_cstring("role"))) {
        return role < role_count && vtree_same_text(vtree_cstring(role_names[role]), vtree_text(tree, member));
    }
    bool checked = (flags & checked_flag) != 0;
    return vtree_same_text(key, vtree_cstring("checked")) && (tree->kind[member] == vtree_true) == checked;
}

uint32_t runner_match_core_text(VText ident, uint32_t wanted) {
    uint32_t found = plain_node(ident);
    uint32_t role = 0;
    uint32_t flags = 0;
    VText label = {NULL, 0};
    uint32_t member = tree_of()->first[wanted];
    bool entry = found != 0 && nodes_a11y(found - 1, &role, &flags, &label);
    while (entry && member != 0 && core_holds(role, flags, label, member)) {
        member = tree_of()->next[member];
    }
    if (entry && member == 0) {
        return outcome_pass;
    }
    (void)runner_fail(entry ? "accessibility tree mismatch on component " : "no accessibility entry for component ", "");
    runner_say_text(ident);
    runner_say(entry ? ": " : "");
    runner_say_text(entry ? vtree_key(tree_of(), member) : vtree_cstring(""));
    return outcome_fail;
}

uint32_t runner_match_core(const char *ident, uint32_t wanted) {
    return runner_match_core_text(vtree_cstring(ident), wanted);
}
