#include <string.h>

#include "conformance/tests/runner/nodes.h"

enum { decimal_base = 10, row_digits_cap = 6 };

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
    uint32_t wanted = vtree_parse(tree_of(), (const uint8_t *)expected->properties, strlen(expected->properties) & UINT32_MAX);
    uint32_t outcome = wanted == 0 ? runner_fail("cannot read the expected properties of ", expected->ident) : outcome_pass;
    for (uint32_t member = tree_of()->first[wanted]; outcome == outcome_pass && member != 0; member = tree_of()->next[member]) {
        outcome = row_holds(found - 1, member) ? outcome_pass : runner_fail("property mismatch on row ", expected->ident);
    }
    vtree_release(tree_of(), wanted);
    return outcome;
}
