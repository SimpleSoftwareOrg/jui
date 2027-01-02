#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "rt/conv.h"

enum { category_count = 7, category_codes_cap = 9 };

typedef struct {
    const char *category;
    const char *codes[category_codes_cap];
} CategoryCodes;

static const CategoryCodes category_table[category_count] = {
    {"ValidationError",
     {"VALIDATION_FAILED", "UNALLOWED_PARENT", "UNALLOWED_CHILD", "INVALID_RESERVED_KEY", "INVALID_FUNCTION_CALL", "UNKNOWN_FUNCTION",
      "INTEGRITY_ERROR", "RECURSION_LIMIT_EXCEEDED", NULL}},
    {"CatalogError", {"CATALOG_NOT_FOUND", "CATALOG_ERROR", NULL}},
    {"IntegrityError", {"INTEGRITY_ERROR", "RECURSION_LIMIT_EXCEEDED", NULL}},
    {"RecursionError", {"RECURSION_LIMIT_EXCEEDED", NULL}},
    {"DataError", {"DATA_ERROR", NULL}},
    {"ExpressionError", {"EXPRESSION_ERROR", NULL}},
    {"ParseError", {"EXPRESSION_ERROR", "VALIDATION_FAILED", NULL}},
};

static VText node_text(uint32_t node) {
    VText empty = {NULL, 0};
    return node == 0 ? empty : vtree_text(&runner.model.tree, node);
}

static bool code_listed(const CategoryCodes *entry, VText code) {
    for (uint32_t i = 0; entry->codes[i] != NULL; i++) {
        if (vtree_same_text(vtree_cstring(entry->codes[i]), code)) {
            return true;
        }
    }
    return false;
}

static bool code_in_category(const char *category, VText code) {
    if (category == NULL) {
        return true;
    }
    for (uint32_t entry = 0; entry < category_count; entry++) {
        if (strcmp(category_table[entry].category, category) == 0) {
            return code_listed(&category_table[entry], code);
        }
    }
    return false;
}

typedef struct {
    VText code;
    VText path;
    VText surface;
    VText call;
    VText message;
} ActualError;

static void describe(const ActualError *actual) {
    runner_say_text(actual->code);
    runner_say(" at '");
    runner_say_text(actual->path);
    runner_say("' on '");
    runner_say_text(actual->surface);
    runner_say("' for call '");
    runner_say_text(actual->call);
    runner_say("': ");
    runner_say_text(actual->message);
}

static bool differs(const char *expected, VText actual) {
    return expected != NULL && !vtree_same_text(vtree_cstring(expected), actual);
}

static const char *error_problem(const ConformanceError *expected, const ActualError *actual) {
    if (!code_in_category(expected->category, actual->code)) {
        return "error category mismatch: got ";
    }
    if (differs(expected->code, actual->code)) {
        return "error code mismatch: got ";
    }
    if (differs(expected->surface_id, actual->surface)) {
        return "error surfaceId mismatch: got ";
    }
    if (differs(expected->path, actual->path)) {
        return "error path mismatch: got ";
    }
    if (differs(expected->function_call_id, actual->call)) {
        return "error functionCallId mismatch: got ";
    }
    return runner_message_holds(expected->message, actual->message) ? NULL : "error message mismatch: got ";
}

static uint32_t judge_error(const ConformanceError *expected, const ActualError *actual) {
    const char *problem = error_problem(expected, actual);
    if (problem == NULL) {
        return outcome_pass;
    }
    runner_say(problem);
    describe(actual);
    return outcome_fail;
}

uint32_t runner_match_error(const ConformanceError *expected) {
    RunnerError *error = &runner.error;
    ActualError actual = {node_text(error->code), node_text(error->path), node_text(error->surface), node_text(error->call),
                          node_text(error->message)};
    return judge_error(expected, &actual);
}

uint32_t runner_match_data_error(const ConformanceError *expected, const char *pointer) {
    VText none = {NULL, 0};
    ActualError actual = {vtree_cstring("DATA_ERROR"), vtree_cstring(pointer), vtree_cstring("data-model"), none, none};
    return judge_error(expected, &actual);
}

bool runner_values_match(uint32_t actual, const char *expected) {
    VTree *tree = &runner.model.tree;
    uint32_t wanted = vtree_parse(tree, (const uint8_t *)expected, conv_at_most_u32(strlen(expected)));
    bool same = wanted != 0 && vtree_equal(tree, actual, wanted);
    vtree_release(tree, wanted);
    return same;
}

static bool property_matches(uint32_t surface, uint32_t actual, uint32_t wanted) {
    VTree *tree = &runner.model.tree;
    uint32_t value = 0;
    if (vtree_equal(tree, actual, wanted) || (actual == 0 && tree->kind[wanted] == vtree_null)) {
        return true;
    }
    if (!runner_expression(actual) || runner_expression(wanted) || runner_evaluate(surface, actual, &value) != outcome_pass) {
        return false;
    }
    bool same = vtree_equal(tree, value, wanted) || runner_same_text(value, wanted);
    vtree_release(tree, value);
    return same;
}

static uint32_t match_properties(uint32_t surface, uint32_t component, const ConformanceComponent *expected) {
    VTree *tree = &runner.model.tree;
    uint32_t wanted = vtree_parse(tree, (const uint8_t *)expected->properties, conv_at_most_u32(strlen(expected->properties)));
    uint32_t outcome = wanted == 0 ? runner_fail("cannot read the expected properties of ", expected->ident) : outcome_pass;
    for (uint32_t member = tree->first[wanted]; outcome == outcome_pass && member != 0; member = tree->next[member]) {
        VText key = vtree_key(tree, member);
        if (!property_matches(surface, vtree_member(tree, component, key), member)) {
            (void)runner_fail("property mismatch on component ", expected->ident);
            runner_say(": ");
            runner_say_text(key);
            outcome = outcome_fail;
        }
    }
    vtree_release(tree, wanted);
    return outcome;
}

static uint32_t resolved(uint32_t surface, uint32_t value) {
    VTree *tree = &runner.model.tree;
    uint32_t path = vtree_member(tree, value, vtree_cstring("@path"));
    uint32_t node = 0;
    if (path == 0 || model_data(&runner.model, surface, vtree_text(tree, path), &node) != model_found) {
        return path == 0 ? value : 0;
    }
    return node;
}

static uint32_t match_attributes(uint32_t surface, uint32_t component, const ConformanceComponent *expected) {
    VTree *tree = &runner.model.tree;
    VText envelope = vtree_cstring("@accessibility");
    uint32_t wanted = vtree_parse(tree, (const uint8_t *)expected->properties, conv_at_most_u32(strlen(expected->properties)));
    uint32_t actual = vtree_member(tree, component, envelope);
    uint32_t outcome = wanted == 0 ? runner_fail("cannot read the expected attributes of ", expected->ident) : outcome_pass;
    uint32_t core = wanted == 0 ? 0 : vtree_member(tree, wanted, vtree_cstring("@core"));
    outcome = outcome == outcome_pass && core != 0 ? runner_match_core(expected->ident, core) : outcome;
    for (uint32_t member = tree->first[vtree_member(tree, wanted, envelope)]; outcome == outcome_pass && member != 0; member = tree->next[member]) {
        VText key = vtree_key(tree, member);
        bool own = !vtree_same_text(key, vtree_cstring("@core"));
        if (own && !vtree_equal(tree, resolved(surface, vtree_member(tree, actual, key)), member)) {
            outcome = runner_fail("accessibility attribute mismatch on component ", expected->ident);
            runner_say(": ");
            runner_say_text(key);
        }
    }
    vtree_release(tree, wanted);
    return outcome;
}

static uint32_t match_accessibility(uint32_t surface, const ConformanceSurface *expected) {
    uint32_t outcome = outcome_pass;
    for (int32_t i = 0; outcome == outcome_pass && i < expected->component_count; i++) {
        const ConformanceComponent *wanted = &expected->components[i];
        uint32_t component = model_component(&runner.model, surface, vtree_cstring(wanted->ident));
        outcome = component == 0 ? runner_fail("missing component ", wanted->ident) : match_attributes(surface, component, wanted);
    }
    return outcome;
}

static uint32_t match_components(uint32_t surface, const ConformanceSurface *expected) {
    uint32_t outcome = outcome_pass;
    if (expected->accessibility) {
        return match_accessibility(surface, expected);
    }
    for (int32_t i = 0; outcome == outcome_pass && i < expected->component_count; i++) {
        const ConformanceComponent *wanted = &expected->components[i];
        uint32_t component = model_component(&runner.model, surface, vtree_cstring(wanted->ident));
        outcome = component == 0 ? runner_match_row(wanted) : match_properties(surface, component, wanted);
    }
    uint32_t count = model_component_count(&runner.model, surface);
    if (outcome == outcome_pass && !expected->subset && (int64_t)count != expected->component_count) {
        outcome = runner_fail("wrong component count on surface ", expected->ident);
    }
    return outcome;
}

static uint32_t match_data(uint32_t surface, const ConformanceSurface *expected) {
    uint32_t root = 0;
    (void)model_data(&runner.model, surface, vtree_cstring("/"), &root);
    return runner_values_match(root, expected->data_model) ? outcome_pass : runner_fail("dataModel mismatch on surface ", expected->ident);
}

static uint32_t match_flags(uint32_t surface, const ConformanceSurface *expected) {
    bool sends = runner.model.send_data_model[surface];
    if (expected->send_data_model >= 0 && sends != (expected->send_data_model != 0)) {
        return runner_fail("sendDataModel mismatch on surface ", expected->ident);
    }
    if (expected->metadata != NULL && !runner_values_match(runner.model.metadata[surface], expected->metadata)) {
        return runner_fail("metadata mismatch on surface ", expected->ident);
    }
    return outcome_pass;
}

uint32_t runner_match_surface(const ConformanceSurface *expected) {
    uint32_t surface = model_surface(&runner.model, vtree_cstring(expected->ident));
    if (expected->exists == 0) {
        return surface == RECORDS_NONE ? outcome_pass : runner_fail("surface should not exist: ", expected->ident);
    }
    if (surface == RECORDS_NONE) {
        return runner_fail("missing surface ", expected->ident);
    }
    uint32_t outcome = match_flags(surface, expected);
    if (outcome == outcome_pass && expected->data_model != NULL) {
        outcome = match_data(surface, expected);
    }
    if (outcome == outcome_pass && expected->component_count >= 0) {
        outcome = match_components(surface, expected);
    }
    return outcome == outcome_pass && expected->checks != NULL ? runner_match_checks(surface, expected->checks) : outcome;
}
