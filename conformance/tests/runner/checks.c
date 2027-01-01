#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "rt/conv.h"

typedef struct {
    uint32_t results;
    uint32_t errors;
    bool valid;
} CheckOutcome;

static const char *const check_keys[] = {"isValid", "validationErrors", "validationResults", "validationResult"};

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static uint32_t member(uint32_t node, const char *key) {
    return node == 0 ? 0 : vtree_member(tree_of(), node, vtree_cstring(key));
}

static bool text_is(uint32_t node, const char *text) {
    return node != 0 && tree_of()->kind[node] == vtree_string && vtree_same_text(vtree_text(tree_of(), node), vtree_cstring(text));
}

static void put_text(uint32_t object, const char *key, uint32_t source) {
    uint32_t copy = vtree_copy(tree_of(), source);
    vtree_set_key(tree_of(), copy, vtree_cstring(key));
    vtree_put(tree_of(), object, copy);
}

static void put_word(uint32_t object, const char *key, const char *word) {
    uint32_t node = vtree_add_text(tree_of(), vtree_string, vtree_cstring(word));
    vtree_set_key(tree_of(), node, vtree_cstring(key));
    vtree_put(tree_of(), object, node);
}

static void put_false(uint32_t object) {
    uint32_t flag = vtree_add(tree_of(), vtree_false);
    vtree_set_key(tree_of(), flag, vtree_cstring("valid"));
    vtree_put(tree_of(), object, flag);
}

static void drop_member(uint32_t object, const char *key) {
    uint32_t found = member(object, key);
    if (found != 0) {
        vtree_detach(tree_of(), found);
        vtree_release(tree_of(), found);
    }
}

static bool text_truth(VText text) {
    static const uint8_t lower[] = "true";
    static const uint8_t upper[] = "TRUE";
    bool same = text.length == sizeof lower - 1;
    for (uint32_t i = 0; same && i < text.length; i++) {
        same = text.bytes[i] == lower[i] || text.bytes[i] == upper[i];
    }
    return same;
}

static bool truth(uint32_t value) {
    VTree *tree = tree_of();
    uint32_t kind = value == 0 ? vtree_null : tree->kind[value];
    if (kind == vtree_number) {
        return vtree_parse_number(vtree_text(tree, value)) != 0;
    }
    return kind == vtree_true || (kind == vtree_string && text_truth(vtree_text(tree, value)));
}

static bool is_result(uint32_t value) {
    uint32_t valid = member(value, "valid");
    return value != 0 && tree_of()->kind[value] == vtree_object && valid != 0 &&
           (tree_of()->kind[valid] == vtree_true || tree_of()->kind[valid] == vtree_false);
}

static uint32_t failed_result(uint32_t check, uint32_t value) {
    uint32_t message = member(check, "message");
    uint32_t condition = member(check, "condition");
    bool result = is_result(value);
    uint32_t object = result ? vtree_copy(tree_of(), value) : vtree_add(tree_of(), vtree_object);
    bool bound = member(condition, "@path") != 0;
    bool keep = result && bound && member(object, "message") != 0;
    if (message != 0 && !keep) {
        drop_member(object, "message");
        put_text(object, "message", message);
    }
    if (!result) {
        put_false(object);
    }
    if (member(object, "severity") == 0) {
        put_word(object, "severity", "error");
    }
    return object;
}

uint32_t runner_failed_check(uint32_t check, uint32_t value) {
    return failed_result(check, value);
}

static void add_result(CheckOutcome *outcome, uint32_t object) {
    VTree *tree = tree_of();
    uint32_t severity = member(object, "severity");
    vtree_append(tree, outcome->results, object);
    if (text_is(severity, "error")) {
        outcome->valid = false;
        uint32_t message = member(object, "message");
        vtree_append(tree, outcome->errors, message != 0 ? vtree_copy(tree, message) : vtree_add(tree, vtree_null));
    }
}

static uint32_t run_check(uint32_t surface, uint32_t check, CheckOutcome *outcome) {
    uint32_t value = 0;
    uint32_t condition = member(check, "condition");
    bool literal = condition != 0 && !runner_expression(condition);
    uint32_t status = literal ? outcome_pass : runner_evaluate(surface, condition, &value);
    value = literal ? condition : value;
    if (status != outcome_pass) {
        return status;
    }
    bool passed = is_result(value) ? tree_of()->kind[member(value, "valid")] == vtree_true : truth(value);
    if (!passed) {
        add_result(outcome, failed_result(check, value));
    }
    if (!literal) {
        vtree_release(tree_of(), value);
    }
    return outcome_pass;
}

static uint32_t outcome_of(uint32_t surface, uint32_t component, CheckOutcome *outcome) {
    VTree *tree = tree_of();
    uint32_t checks = member(component, "@checks");
    outcome->results = vtree_add(tree, vtree_array);
    outcome->errors = vtree_add(tree, vtree_array);
    outcome->valid = true;
    uint32_t status = outcome_pass;
    for (uint32_t i = 0; status == outcome_pass && checks != 0 && i < tree->count[checks]; i++) {
        status = run_check(surface, vtree_item(tree, checks, i), outcome);
    }
    return status;
}

static bool subset_of(uint32_t actual, uint32_t wanted) {
    VTree *tree = tree_of();
    for (uint32_t item = tree->first[wanted]; item != 0; item = tree->next[item]) {
        uint32_t found = vtree_member(tree, actual, vtree_key(tree, item));
        if (found == 0 || !vtree_equal(tree, found, item)) {
            return false;
        }
    }
    return true;
}

static bool key_holds(uint32_t key, const CheckOutcome *outcome, uint32_t wanted) {
    VTree *tree = tree_of();
    if (key == 0) {
        return (tree->kind[wanted] == vtree_true) == outcome->valid;
    }
    if (key == 1) {
        return vtree_equal(tree, outcome->errors, wanted);
    }
    if (key == 2) {
        return vtree_equal(tree, outcome->results, wanted);
    }
    uint32_t first = vtree_item(tree, outcome->results, 0);
    return first != 0 ? subset_of(first, wanted) : tree->kind[member(wanted, "valid")] == vtree_true;
}

static uint32_t match_component(uint32_t surface, uint32_t key, uint32_t wanted) {
    VTree *tree = tree_of();
    VText ident = vtree_key(tree, wanted);
    char name[256];
    uint32_t length = ident.length < sizeof name - 1 ? ident.length : sizeof name - 1;
    memcpy(name, ident.bytes, length);
    name[length] = 0;
    uint32_t component = model_component(&runner.model, surface, ident);
    CheckOutcome outcome;
    uint32_t status = component == 0 ? runner_fail("missing component ", name) : outcome_of(surface, component, &outcome);
    if (status != outcome_pass) {
        return status;
    }
    bool holds = key_holds(key, &outcome, wanted);
    vtree_release(tree, outcome.results);
    vtree_release(tree, outcome.errors);
    return holds ? outcome_pass : runner_fail(check_keys[key], name);
}

uint32_t runner_match_checks(uint32_t surface, const char *expected) {
    VTree *tree = tree_of();
    uint32_t wanted = vtree_parse(tree, (const uint8_t *)expected, conv_at_most_u32(strlen(expected)));
    uint32_t status = wanted == 0 ? runner_fail("cannot read the expected checks", "") : outcome_pass;
    for (uint32_t key = 0; status == outcome_pass && key < sizeof check_keys / sizeof check_keys[0]; key++) {
        uint32_t group = member(wanted, check_keys[key]);
        for (uint32_t item = group == 0 ? 0 : tree->first[group]; status == outcome_pass && item != 0; item = tree->next[item]) {
            status = match_component(surface, key, item);
        }
    }
    vtree_release(tree, wanted);
    return status;
}
