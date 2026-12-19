#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"

static uint8_t data_text[runner_data_model_bytes];

static void keyed(VTree *tree, uint32_t object, const char *key, uint32_t value) {
    vtree_set_key(tree, value, vtree_cstring(key));
    vtree_put(tree, object, value);
}

static bool add_surface(uint32_t surfaces, uint32_t surface) {
    VTree *tree = &runner.model.tree;
    uint32_t length = protocol_data_model(&runner.protocol, surface, data_text, sizeof data_text);
    uint32_t data = length > 0 ? vtree_parse(tree, data_text, length) : 0;
    if (data == 0) {
        return false;
    }
    vtree_set_key(tree, data, vtree_text(tree, runner.model.surface_name[surface]));
    vtree_put(tree, surfaces, data);
    return true;
}

static uint32_t renderer_data_model(const char *version) {
    VTree *tree = &runner.model.tree;
    uint32_t surfaces = vtree_add(tree, vtree_object);
    bool whole = true;
    for (uint32_t surface = 0; whole && strcmp(version, "1.0") == 0 && surface < records_cap_surface; surface++) {
        bool reported = runner.model.active[surface] && runner.model.send_data_model[surface];
        whole = !reported || add_surface(surfaces, surface);
    }
    if (!whole || tree->first[surfaces] == 0) {
        vtree_release(tree, surfaces);
        return whole ? vtree_add(tree, vtree_null) : 0;
    }
    uint32_t root = vtree_add(tree, vtree_object);
    keyed(tree, root, "version", vtree_add_text(tree, vtree_string, vtree_cstring(version)));
    keyed(tree, root, "surfaces", surfaces);
    return root;
}

uint32_t runner_renderer_case(const ConformanceCase *test_case) {
    uint32_t outcome = runner_message_case(test_case);
    if (outcome != outcome_pass) {
        return outcome;
    }
    uint32_t actual = renderer_data_model(test_case->version);
    bool same = actual != 0 && runner_values_match(actual, test_case->expected);
    vtree_release(&runner.model.tree, actual);
    return same ? outcome_pass : runner_fail("renderer data model mismatch, expected ", test_case->expected);
}
