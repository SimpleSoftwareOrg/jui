#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "rt/conv.h"

enum { join_bytes = 16384, pending_cap = 512, strip_cap = 256, case_bit = 0x20 };

typedef struct {
    uint32_t nodes[pending_cap];
    uint32_t used;
} Pending;

static uint8_t joined[join_bytes];
static Pending pending;
static uint32_t stripped[strip_cap];

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static uint8_t folded(uint8_t byte) {
    return byte >= 'A' && byte <= 'Z' ? byte | case_bit : byte;
}

static bool same_at(VText text, uint32_t spot, VText word) {
    for (uint32_t i = 0; i < word.length; i++) {
        if (folded(text.bytes[spot + i]) != folded(word.bytes[i])) {
            return false;
        }
    }
    return true;
}

bool runner_message_holds(const char *expected, VText actual) {
    if (expected == NULL) {
        return true;
    }
    VText word = vtree_cstring(expected);
    for (uint32_t spot = 0; spot + word.length <= actual.length; spot++) {
        if (same_at(actual, spot, word)) {
            return true;
        }
    }
    return false;
}

bool runner_early_refusal(const ConformanceStep *step) {
    VText code = vtree_text(tree_of(), runner.error.code);
    bool refused = vtree_same_text(code, vtree_cstring("VALIDATION_FAILED")) || vtree_same_text(code, vtree_cstring("EXPRESSION_ERROR")) ||
                   vtree_same_text(code, vtree_cstring("INVALID_FUNCTION_CALL"));
    for (uint32_t i = 0; refused && i < step->value_count; i++) {
        const ConformanceError *error = step->values[i].error;
        if (error != NULL && error->category != NULL && strcmp(error->category, "ExpressionError") == 0) {
            return true;
        }
    }
    return false;
}

static void say_value(uint32_t node) {
    VTree *tree = tree_of();
    if (node != 0 && tree->kind[node] == vtree_string) {
        runner_say("'");
        runner_say_text(vtree_text(tree, node));
        runner_say("'");
    } else {
        runner_say(node == 0 ? "nothing" : "a non-string value");
    }
}

static uint32_t judge_failure(const ConformanceValue *value) {
    VText reason = {NULL, 0};
    bool expression = runner_evaluation_error(&reason);
    if (value->error == NULL || !expression) {
        runner_say(expression ? "evaluation failed: " : "evaluation failed without an expression error: ");
        runner_say_text(reason);
        return outcome_fail;
    }
    if (!runner_message_holds(value->error->message, reason)) {
        runner_say("expression error message mismatch: got ");
        runner_say_text(reason);
        return outcome_fail;
    }
    return outcome_pass;
}

static uint32_t judge_result(const ConformanceValue *value, uint32_t result) {
    if (value->error != NULL) {
        runner_say("expected an expression error, got ");
        say_value(result);
        return outcome_fail;
    }
    uint32_t actual = value->mode == value_validity ? vtree_member(tree_of(), result, vtree_cstring("valid")) : result;
    if (runner_values_match(actual, value->expect)) {
        return outcome_pass;
    }
    runner_say("evaluated value mismatch on ");
    runner_say(value->component);
    runner_say(": got ");
    say_value(actual);
    return outcome_fail;
}

static void pending_push_items(uint32_t array) {
    for (uint32_t child = tree_of()->last[array]; child != 0 && pending.used < pending_cap; child = tree_of()->prev[child]) {
        pending.nodes[pending.used] = child;
        pending.used++;
    }
}

static void collect(uint32_t parts, uint32_t template) {
    VTree *tree = tree_of();
    pending.used = 0;
    pending.nodes[0] = template;
    pending.used = template != 0 ? 1 : 0;
    while (pending.used > 0) {
        pending.used--;
        uint32_t node = pending.nodes[pending.used];
        uint32_t concat = tree->kind[node] == vtree_object ? vtree_member(tree, node, vtree_cstring("@concat")) : 0;
        if (concat != 0) {
            pending_push_items(concat);
        } else {
            vtree_append(tree, parts, vtree_copy(tree, node));
        }
    }
}

static uint32_t flush(uint32_t parts, uint32_t length) {
    if (length > 0) {
        VText text = {joined, length};
        vtree_append(tree_of(), parts, vtree_add_text(tree_of(), vtree_string, text));
    }
    return 0;
}

static uint32_t join_piece(uint32_t parts, uint32_t child, uint32_t length) {
    VTree *tree = tree_of();
    bool text = tree->kind[child] == vtree_string || tree->kind[child] == vtree_null;
    VText piece = tree->kind[child] == vtree_string ? vtree_text(tree, child) : vtree_cstring("");
    if (!text || piece.length > join_bytes - length) {
        uint32_t rest = flush(parts, length);
        vtree_append(tree, parts, child);
        return rest;
    }
    memcpy(joined + length, piece.bytes, piece.length);
    vtree_release(tree, child);
    return length + piece.length;
}

static uint32_t joined_parts(uint32_t raw) {
    VTree *tree = tree_of();
    uint32_t parts = vtree_add(tree, vtree_array);
    uint32_t length = 0;
    for (uint32_t child = tree->first[raw]; child != 0; child = tree->first[raw]) {
        vtree_detach(tree, child);
        length = join_piece(parts, child, length);
    }
    flush(parts, length);
    vtree_release(tree, raw);
    return parts;
}

static bool catalog_member(uint32_t node) {
    VTree *tree = tree_of();
    uint32_t parent = tree->parent[node];
    return vtree_same_text(vtree_key(tree, node), vtree_cstring("catalogId")) && vtree_member(tree, parent, vtree_cstring("@call")) != 0;
}

static uint32_t next_node(uint32_t node, uint32_t root) {
    VTree *tree = tree_of();
    if (tree->first[node] != 0) {
        return tree->first[node];
    }
    while (node != root && node != 0 && tree->next[node] == 0) {
        node = tree->parent[node];
    }
    return node == root || node == 0 ? 0 : tree->next[node];
}

static void strip_catalogs(uint32_t root) {
    uint32_t count = 0;
    for (uint32_t node = next_node(root, root); node != 0 && count < strip_cap; node = next_node(node, root)) {
        if (catalog_member(node)) {
            stripped[count] = node;
            count++;
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        vtree_detach(tree_of(), stripped[i]);
        vtree_release(tree_of(), stripped[i]);
    }
}

static uint32_t match_parts(uint32_t property, const ConformanceValue *value) {
    VTree *tree = tree_of();
    uint32_t template = vtree_member(tree, vtree_member(tree, property, vtree_cstring("args")), vtree_cstring("value"));
    uint32_t raw = vtree_add(tree, vtree_array);
    collect(raw, template != 0 ? template : property);
    uint32_t parts = joined_parts(raw);
    strip_catalogs(parts);
    bool same = runner_values_match(parts, value->expect);
    vtree_release(tree, parts);
    return same ? outcome_pass : runner_fail("template parts mismatch on ", value->component);
}

static uint32_t property_of(const ConformanceValue *value, uint32_t *surface) {
    *surface = model_surface(&runner.model, vtree_cstring(value->surface));
    uint32_t component = *surface == RECORDS_NONE ? 0 : model_component(&runner.model, *surface, vtree_cstring(value->component));
    return component == 0 ? 0 : vtree_member(tree_of(), component, vtree_cstring(value->property));
}

static uint32_t judge_expression(const ConformanceValue *value, uint32_t surface, uint32_t property) {
    if (!runner_expression(property)) {
        return judge_result(value, property);
    }
    uint32_t result = 0;
    if (runner_evaluate(surface, property, &result) != outcome_pass) {
        return result == 0 && runner.verdict->length == 0 ? judge_failure(value) : outcome_fail;
    }
    uint32_t outcome = judge_result(value, result);
    vtree_release(tree_of(), result);
    return outcome;
}

static uint32_t match_value(const ConformanceValue *value) {
    uint32_t surface = 0;
    uint32_t property = property_of(value, &surface);
    if (property == 0) {
        return runner_fail("no property to evaluate on ", value->component);
    }
    return value->mode == value_parts ? match_parts(property, value) : judge_expression(value, surface, property);
}

uint32_t runner_refused_values(const ConformanceStep *step) {
    uint32_t outcome = outcome_pass;
    for (uint32_t i = 0; outcome == outcome_pass && i < step->value_count; i++) {
        const ConformanceValue *value = &step->values[i];
        uint32_t surface = model_surface(&runner.model, vtree_cstring(value->surface));
        uint32_t call = vtree_parse(tree_of(), (const uint8_t *)value->call, conv_at_most_u32(strlen(value->call)));
        outcome = call == 0 ? runner_fail("cannot read the call of ", value->component) : judge_expression(value, surface, call);
    }
    return outcome;
}

static uint32_t number_text(double number, uint8_t *out, uint32_t room) {
    uint32_t length = 0;
    snprintf((char *)out, room, "%.15g", number);
    while (length < room && out[length] != 0) {
        length++;
    }
    return length;
}

bool runner_same_text(uint32_t value, uint32_t wanted) {
    VTree *tree = tree_of();
    VText text = vtree_text(tree, wanted);
    uint32_t kind = value == 0 ? vtree_free : tree->kind[value];
    if (wanted == 0 || tree->kind[wanted] != vtree_string) {
        return false;
    }
    if (kind == vtree_true || kind == vtree_false) {
        return vtree_same_text(text, vtree_cstring(kind == vtree_true ? "true" : "false"));
    }
    if (kind != vtree_number) {
        return false;
    }
    VText shown = {joined, number_text(tree->number[value], joined, join_bytes)};
    return shown.length > 0 && vtree_same_text(text, shown);
}

uint32_t runner_match_values(const ConformanceStep *step) {
    uint32_t outcome = outcome_pass;
    for (uint32_t i = 0; outcome == outcome_pass && i < step->value_count; i++) {
        outcome = match_value(&step->values[i]);
    }
    return outcome;
}
