#include <string.h>

#include "conformance/tests/runner/nodes.h"

enum { line_other = 0, line_error = 1, line_action = 2 };

typedef struct {
    uint32_t error_item;
    uint32_t action_item;
    bool check_errors;
    bool check_actions;
} LineState;

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static uint32_t member(uint32_t object, const char *key) {
    return object == 0 ? 0 : vtree_member(tree_of(), object, vtree_cstring(key));
}

static bool holds(VText line, VText part) {
    for (uint32_t offset = 0; part.length <= line.length && offset <= line.length - part.length; offset++) {
        if (memcmp(line.bytes + offset, part.bytes, part.length) == 0) {
            return true;
        }
    }
    return false;
}

static bool error_matches(VText line, uint32_t wanted) {
    bool matched = true;
    for (uint32_t pair = tree_of()->first[wanted]; pair != 0 && matched; pair = tree_of()->next[pair]) {
        matched = holds(line, vtree_text(tree_of(), pair));
    }
    return matched;
}

static bool is_empty_object(uint32_t node) {
    return node != 0 && tree_of()->kind[node] == vtree_object && tree_of()->first[node] == 0;
}

static bool match_any(uint32_t node) {
    VTree *tree = tree_of();
    uint32_t only = node != 0 && tree->kind[node] == vtree_object ? tree->first[node] : 0;
    return only != 0 && tree->next[only] == 0 && vtree_same_text(vtree_key(tree, only), vtree_cstring("$match")) &&
           tree->kind[only] == vtree_string && vtree_same_text(vtree_text(tree, only), vtree_cstring("any"));
}

static bool wanted_matches(uint32_t action, uint32_t want) {
    VTree *tree = tree_of();
    VText key = vtree_key(tree, want);
    uint32_t have = vtree_member(tree, action, key);
    if (match_any(want)) {
        return have != 0 && tree->kind[have] != vtree_null;
    }
    if (have == 0) {
        return tree->kind[want] == vtree_null || (vtree_same_text(key, vtree_cstring("context")) && is_empty_object(want));
    }
    return vtree_equal(tree, have, want);
}

static bool omitted_ok(uint32_t action, uint32_t wanted) {
    uint32_t context = member(action, "context");
    bool context_ok = member(wanted, "context") != 0 || context == 0 || is_empty_object(context);
    bool message_ok = member(wanted, "userMessage") != 0 || member(action, "userMessage") == 0;
    return context_ok && message_ok;
}

static bool action_matches(VText line, uint32_t wanted) {
    uint32_t parsed = vtree_parse(tree_of(), line.bytes, line.length);
    uint32_t action = parsed == 0 ? 0 : member(parsed, "action");
    bool valid_want = wanted != 0 && tree_of()->kind[wanted] == vtree_object;
    bool same = action != 0 && valid_want && omitted_ok(action, wanted);
    for (uint32_t want = tree_of()->first[wanted]; same && want != 0; want = tree_of()->next[want]) {
        same = wanted_matches(action, want);
    }
    if (parsed != 0) {
        vtree_release(tree_of(), parsed);
    }
    return same;
}

static bool active_list(uint32_t list) {
    return list != 0 && tree_of()->kind[list] != vtree_null;
}

static uint32_t line_kind(VText line) {
    uint32_t parsed = vtree_parse(tree_of(), line.bytes, line.length);
    bool is_error = parsed != 0 && member(parsed, "error") != 0;
    bool is_action = parsed != 0 && member(parsed, "action") != 0;
    if (parsed != 0) {
        vtree_release(tree_of(), parsed);
    }
    return is_error == is_action ? line_other : (is_error ? line_error : line_action);
}

static LineState open_lines(uint32_t errors, uint32_t actions) {
    bool check_errors = active_list(errors);
    bool check_actions = active_list(actions);
    return (LineState){check_errors ? tree_of()->first[errors] : 0, check_actions ? tree_of()->first[actions] : 0, check_errors,
                       check_actions};
}

static uint32_t judge_one(VText line, LineState *state) {
    uint32_t kind = state->check_errors && state->check_actions ? line_kind(line) : (state->check_actions ? line_action : line_error);
    bool is_action = kind == line_action;
    uint32_t *slot = is_action ? &state->action_item : &state->error_item;
    bool matched = kind != line_other && *slot != 0 && (is_action ? action_matches(line, *slot) : error_matches(line, *slot));
    if (!matched) {
        return runner_fail("an outbound message differs from the expected ones", "");
    }
    *slot = tree_of()->next[*slot];
    return outcome_pass;
}

uint32_t nodes_judge_lines(uint32_t errors, uint32_t actions) {
    LineState state = open_lines(errors, actions);
    if (!state.check_errors && !state.check_actions) {
        return outcome_pass;
    }
    uint32_t length = 0;
    const uint8_t *bytes = protocol_json(&runner.protocol, &length);
    uint32_t start = 0;
    uint32_t outcome = outcome_pass;
    for (uint32_t end = 0; end < length && outcome == outcome_pass; end++) {
        if (bytes[end] == '\n') {
            outcome = judge_one((VText){bytes + start, end - start}, &state);
            start = end + 1;
        }
    }
    if (outcome == outcome_pass && (state.error_item != 0 || state.action_item != 0)) {
        return runner_fail("the renderer did not send an expected message", "");
    }
    return outcome;
}
