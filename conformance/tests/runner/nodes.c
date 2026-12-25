#include <string.h>

#include "conformance/tests/runner/nodes.h"

enum { nodes_message_bytes = 8192, nodes_whole_cap = 65536, line_other = 0, line_error = 1, line_action = 2 };

static const char digit_chars[] = "0123456789";

static const uint32_t nodes_unchecked = UINT32_MAX;

static char message_text[nodes_message_bytes];
static uint32_t message_length;
static VText surface_ident;

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static uint32_t member(uint32_t object, const char *key) {
    return object == 0 ? 0 : vtree_member(tree_of(), object, vtree_cstring(key));
}

static uint32_t whole(uint32_t node) {
    if (node == 0 || tree_of()->kind[node] != vtree_number) {
        return nodes_unchecked;
    }
    for (uint32_t value = 0; value < nodes_whole_cap; value++) {
        if ((double)value == tree_of()->number[node]) {
            return value;
        }
    }
    return nodes_unchecked;
}

static uint32_t count_at(uint32_t list, uint32_t index) {
    return whole(list == 0 ? 0 : vtree_item(tree_of(), list, index));
}

static uint32_t length_of(uint32_t list) {
    uint32_t length = 0;
    for (uint32_t item = list == 0 ? 0 : tree_of()->first[list]; item != 0; item = tree_of()->next[item]) {
        length++;
    }
    return length;
}

static uint32_t node_fail(const char *text, uint32_t node, VText detail) {
    char place[] = {'n', 'o', 'd', 'e', ' ', digit_chars[node / 10 % 10], digit_chars[node % 10], ':', ' ', 0};
    runner_say(place);
    runner_say(text);
    runner_say_text(detail);
    return outcome_fail;
}

static uint32_t judge_member(uint32_t node, uint32_t spec, const char *key, const char *model_key) {
    uint32_t wanted = member(spec, key);
    uint32_t actual = member(nodes_model(node), model_key);
    if (wanted == 0 || (actual != 0 && vtree_equal(tree_of(), actual, wanted))) {
        return outcome_pass;
    }
    return node_fail(key, node, actual != 0 ? vtree_text(tree_of(), actual) : vtree_cstring(" absent"));
}

static uint32_t judge_pointer(uint32_t node, uint32_t spec) {
    uint32_t wanted = member(spec, "data");
    VText actual = nodes_pointer(node);
    VText root = vtree_cstring("/");
    actual = actual.length == 0 ? root : actual;
    bool same = wanted == 0 || vtree_same_text(vtree_text(tree_of(), wanted), actual);
    return same ? outcome_pass : node_fail("data path ", node, actual);
}

static uint32_t judge_prop(uint32_t node, uint32_t prop) {
    VText name = vtree_text(tree_of(), member(prop, "name"));
    uint32_t value = 0;
    if (nodes_value(node, name, &value) != outcome_pass || !vtree_equal(tree_of(), value, member(prop, "value"))) {
        return node_fail("resolved value of ", node, name);
    }
    uint32_t bound = member(prop, "bound");
    VText path;
    bool writable = nodes_binding(node, name, &path);
    if (bound != 0 && (tree_of()->kind[bound] == vtree_true) != writable) {
        return node_fail("writable differs for ", node, name);
    }
    return outcome_pass;
}

static uint32_t judge_props(uint32_t node, uint32_t spec) {
    uint32_t outcome = outcome_pass;
    for (uint32_t prop = tree_of()->first[member(spec, "props")]; prop != 0 && outcome == outcome_pass; prop = tree_of()->next[prop]) {
        outcome = judge_prop(node, prop);
    }
    for (uint32_t name = tree_of()->first[member(spec, "actions")]; name != 0 && outcome == outcome_pass; name = tree_of()->next[name]) {
        bool present = vtree_member(tree_of(), nodes_model(node), vtree_text(tree_of(), name)) != 0;
        outcome = present ? outcome_pass : node_fail("no action ", node, vtree_text(tree_of(), name));
    }
    return outcome;
}

static uint32_t judge_metadata(uint32_t node, uint32_t spec) {
    VTree *tree = tree_of();
    uint32_t wanted = member(spec, "metadata");
    if (wanted == 0) {
        return outcome_pass;
    }
    uint32_t actual = member(nodes_model(node), "@metadata");
    bool absent = tree->kind[wanted] == vtree_null;
    bool same = absent ? actual == 0 : actual != 0 && vtree_equal(tree, actual, wanted);
    return same ? outcome_pass : node_fail("metadata differs", node, vtree_cstring(""));
}

static uint32_t judge_pending(uint32_t node, uint32_t spec) {
    uint32_t wanted = member(spec, "pending");
    bool pending = wanted != 0 && tree_of()->kind[wanted] == vtree_true;
    if (wanted != 0 && nodes_pending(node) != pending) {
        return node_fail("pending state differs", node, vtree_cstring(""));
    }
    uint32_t ident = member(spec, "id");
    bool named = !nodes_pending(node) || ident == 0 || vtree_same_text(vtree_text(tree_of(), ident), nodes_pending_ident(node));
    return named ? outcome_pass : node_fail("pending id differs: ", node, nodes_pending_ident(node));
}

static uint32_t judge_occupies(uint32_t node, uint32_t spec) {
    uint32_t wanted = member(spec, "occupies");
    bool occupies = wanted == 0 || tree_of()->kind[wanted] == vtree_true;
    return wanted == 0 || nodes_occupies(node) == occupies ? outcome_pass : node_fail("layout space differs", node, vtree_cstring(""));
}

static uint32_t judge_node(uint32_t node, uint32_t spec) {
    uint32_t parent = whole(member(spec, "parent"));
    if (parent != nodes_unchecked && nodes_frame()->shots[node].parent != parent) {
        return node_fail("parent differs", node, vtree_cstring(""));
    }
    uint32_t outcome = judge_pending(node, spec);
    outcome = outcome == outcome_pass ? judge_occupies(node, spec) : outcome;
    if (outcome != outcome_pass || nodes_pending(node)) {
        return outcome;
    }
    outcome = judge_member(node, spec, "id", "id");
    outcome = outcome == outcome_pass ? judge_member(node, spec, "type", "component") : outcome;
    outcome = outcome == outcome_pass ? judge_pointer(node, spec) : outcome;
    outcome = outcome == outcome_pass ? judge_props(node, spec) : outcome;
    return outcome == outcome_pass ? judge_metadata(node, spec) : outcome;
}

static uint32_t judge_nodes(uint32_t list) {
    uint32_t count = nodes_frame()->count;
    if (list == 0 || tree_of()->kind[list] == vtree_null) {
        return outcome_pass;
    }
    if (length_of(list) != count) {
        char counts[] = {digit_chars[count / 10 % 10], digit_chars[count % 10], 0};
        return runner_fail("mounted node count differs: ", counts);
    }
    uint32_t outcome = outcome_pass;
    for (uint32_t node = 0; node < count && outcome == outcome_pass; node++) {
        outcome = judge_node(node, vtree_item(tree_of(), list, node));
    }
    return outcome;
}

static uint32_t judge_counts(uint32_t list, bool created, bool metadata, const char *what) {
    const NodeFrame *frame = nodes_frame();
    for (uint32_t node = 0; list != 0 && node < frame->count; node++) {
        const NodeShot *shot = &frame->shots[node];
        uint32_t wanted = count_at(list, node);
        uint32_t actual = metadata ? shot->marked : shot->emitted;
        if (shot->created == created && wanted != nodes_unchecked && wanted != actual) {
            return node_fail(what, node, vtree_cstring(" count differs"));
        }
    }
    return outcome_pass;
}

static uint32_t judge_same(uint32_t list, bool created) {
    for (uint32_t item = list == 0 ? 0 : tree_of()->first[list]; item != 0; item = tree_of()->next[item]) {
        uint32_t node = whole(item);
        if (node >= nodes_frame()->count || nodes_frame()->shots[node].created != created) {
            return node_fail(created ? "not a new node" : "not the same node", node, vtree_cstring(""));
        }
    }
    return outcome_pass;
}

static uint32_t judge_silent(uint32_t silent) {
    uint32_t length = 0;
    (void)protocol_json(&runner.protocol, &length);
    bool quiet = silent == 0 || tree_of()->kind[silent] != vtree_true || length == 0;
    return quiet ? outcome_pass : runner_fail("the renderer sent a message to the agent", "");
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

static bool wanted_matches(uint32_t action, uint32_t want) {
    VTree *tree = tree_of();
    VText key = vtree_key(tree, want);
    uint32_t have = vtree_member(tree, action, key);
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

typedef struct {
    uint32_t error_item;
    uint32_t action_item;
    bool check_errors;
    bool check_actions;
} LineState;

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

static uint32_t judge_lines(uint32_t errors, uint32_t actions) {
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

static uint32_t judge_data(uint32_t list) {
    uint32_t surface = model_surface(&runner.model, surface_ident);
    for (uint32_t item = list == 0 ? 0 : tree_of()->first[list]; item != 0; item = tree_of()->next[item]) {
        VText pointer = vtree_text(tree_of(), member(item, "path"));
        uint32_t node = 0;
        (void)model_data(&runner.model, surface, pointer, &node);
        if (node == 0 || !vtree_equal(tree_of(), node, member(item, "value"))) {
            runner_say("data differs at ");
            runner_say_text(pointer);
            return outcome_fail;
        }
    }
    return outcome_pass;
}

static uint32_t node_named(VText ident) {
    for (uint32_t node = 0; node < nodes_frame()->count; node++) {
        if (vtree_same_text(vtree_text(tree_of(), member(nodes_model(node), "id")), ident)) {
            return node;
        }
    }
    return UINT32_MAX;
}

static uint32_t judge_gone(uint32_t list) {
    for (uint32_t item = list == 0 ? 0 : tree_of()->first[list]; item != 0; item = tree_of()->next[item]) {
        if (node_named(vtree_text(tree_of(), item)) != UINT32_MAX) {
            return runner_fail("a removed component is still mounted: ", "");
        }
    }
    return outcome_pass;
}

static uint32_t judge_removed(uint32_t spec) {
    uint32_t removed = member(spec, "removed");
    bool empty = removed == 0 || tree_of()->kind[removed] != vtree_true || nodes_frame()->count == 0;
    return empty ? judge_gone(member(spec, "gone")) : runner_fail("the deleted surface still has mounted nodes", "");
}

static uint32_t resolved_attr(uint32_t value) {
    uint32_t path = member(value, "@path");
    uint32_t node = 0;
    uint32_t surface = path == 0 ? RECORDS_NONE : model_surface(&runner.model, surface_ident);
    if (path == 0 || surface == RECORDS_NONE || model_data(&runner.model, surface, vtree_text(tree_of(), path), &node) != model_found) {
        return path == 0 ? value : 0;
    }
    return node;
}

static uint32_t judge_declared(uint32_t node, uint32_t wanted) {
    uint32_t held = member(nodes_model(node), "@accessibility");
    for (uint32_t pair = wanted == 0 ? 0 : tree_of()->first[wanted]; pair != 0; pair = tree_of()->next[pair]) {
        uint32_t actual = held == 0 ? 0 : vtree_member(tree_of(), held, vtree_key(tree_of(), pair));
        if (actual == 0 || !vtree_equal(tree_of(), resolved_attr(actual), pair)) {
            return node_fail("accessibility attribute differs: ", node, vtree_key(tree_of(), pair));
        }
    }
    return outcome_pass;
}

static uint32_t judge_a11y(uint32_t list) {
    uint32_t outcome = outcome_pass;
    for (uint32_t item = list == 0 ? 0 : tree_of()->first[list]; item != 0 && outcome == outcome_pass; item = tree_of()->next[item]) {
        VText ident = vtree_text(tree_of(), member(item, "id"));
        uint32_t node = node_named(ident);
        uint32_t core = member(item, "core");
        outcome = node == UINT32_MAX ? runner_fail("no node for an accessibility entry", "") : judge_declared(node, member(item, "model"));
        outcome = outcome == outcome_pass && core != 0 ? runner_match_core_text(ident, core) : outcome;
    }
    return outcome;
}

static uint32_t judge_outbound(uint32_t spec) {
    uint32_t outcome = judge_silent(member(spec, "silent"));
    outcome = outcome == outcome_pass ? judge_lines(member(spec, "errors"), member(spec, "actions")) : outcome;
    outcome = outcome == outcome_pass && nodes_watched_seen() ? runner_fail("a record carries the dropped theme", "") : outcome;
    outcome = outcome == outcome_pass ? judge_removed(spec) : outcome;
    return outcome == outcome_pass ? judge_a11y(member(spec, "a11y")) : outcome;
}

static uint32_t judge_step(uint32_t spec) {
    uint32_t outcome = judge_nodes(member(spec, "nodes"));
    outcome = outcome == outcome_pass ? judge_counts(member(spec, "emissions"), false, false, "emissions") : outcome;
    outcome = outcome == outcome_pass ? judge_counts(member(spec, "created"), true, false, "created emissions") : outcome;
    outcome = outcome == outcome_pass ? judge_counts(member(spec, "metadata"), false, true, "metadata emissions") : outcome;
    outcome = outcome == outcome_pass ? judge_same(member(spec, "same"), false) : outcome;
    outcome = outcome == outcome_pass ? judge_same(member(spec, "fresh"), true) : outcome;
    outcome = outcome == outcome_pass ? judge_outbound(spec) : outcome;
    return outcome == outcome_pass ? judge_data(member(spec, "data")) : outcome;
}

static void put(VText text) {
    uint32_t room = nodes_message_bytes - 1 - message_length;
    uint32_t length = text.length < room ? text.length : room;
    memcpy(message_text + message_length, text.bytes, length);
    message_length += length;
    message_text[message_length] = 0;
}

static bool compose_write(uint32_t write) {
    VTree *tree = tree_of();
    uint32_t ident = member(write, "id");
    uint32_t node = ident != 0 ? node_named(vtree_text(tree, ident)) : whole(member(write, "node"));
    VText path;
    if (node >= nodes_frame()->count || !nodes_binding(node, vtree_text(tree, member(write, "property")), &path)) {
        return false;
    }
    message_length = 0;
    put(vtree_cstring("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\""));
    put(surface_ident);
    put(vtree_cstring("\",\"path\":\""));
    put(path.length > 0 && path.bytes[0] == '/' ? vtree_cstring("") : nodes_pointer(node));
    put(path.length > 0 && path.bytes[0] == '/' ? vtree_cstring("") : vtree_cstring("/"));
    put(path);
    put(vtree_cstring("\",\"value\":"));
    put(vtree_text(tree, member(write, "value")));
    put(vtree_cstring("}}"));
    return message_length + 1 < nodes_message_bytes;
}

static uint32_t feed_one(const char *message) {
    if (runner_feed(message)) {
        return runner_fail_node("unexpected error ", runner.error.code);
    }
    nodes_settle();
    return outcome_pass;
}

static uint32_t invoke(uint32_t spec) {
    uint32_t node = whole(member(spec, "node"));
    if (node >= nodes_frame()->count) {
        return runner_fail("no node to invoke", "");
    }
    VText ident = vtree_text(tree_of(), member(nodes_model(node), "id"));
    return runner_invoke(model_surface(&runner.model, surface_ident), ident, spec);
}

static uint32_t tap(uint32_t target) {
    uint32_t node = node_named(vtree_text(tree_of(), target));
    return node != UINT32_MAX && nodes_tap(node) ? outcome_pass : runner_fail("no node on screen to tap", "");
}

static uint32_t prepare_step(uint32_t spec) {
    uint32_t write = member(spec, "write") != 0 ? member(spec, "write") : member(spec, "input");
    uint32_t outcome = outcome_pass;
    uint32_t length = 0;
    (void)protocol_json(&runner.protocol, &length);
    protocol_json_drained(&runner.protocol, length);
    nodes_step();
    if (write != 0) {
        outcome = compose_write(write) ? feed_one(message_text) : runner_fail("no binding to write through", "");
    }
    outcome = outcome == outcome_pass && member(spec, "invoke") != 0 ? invoke(member(spec, "invoke")) : outcome;
    nodes_watch(member(spec, "absent") != 0 ? vtree_text(tree_of(), member(spec, "absent")) : vtree_cstring(""));
    return outcome;
}

static uint32_t run_step(const ConformanceStep *step, uint32_t spec) {
    uint32_t outcome = prepare_step(spec);
    runner.protocol.allowed = step->allowed >= 0 ? (uint32_t)step->allowed : runner.allowed;
    for (uint32_t i = 0; i < step->message_count && outcome == outcome_pass; i++) {
        outcome = feed_one(step->messages[i]);
    }
    runner.protocol.allowed = runner.allowed;
    outcome = outcome == outcome_pass && member(spec, "tap") != 0 ? tap(member(spec, "tap")) : outcome;
    return outcome == outcome_pass ? judge_step(spec) : outcome;
}

static uint32_t run_steps(const ConformanceCase *test_case, uint32_t spec) {
    uint32_t steps = member(spec, "steps");
    uint32_t outcome = outcome_pass;
    surface_ident = vtree_text(tree_of(), member(spec, "surface"));
    nodes_typed(member(spec, "booleans"));
    nodes_settle();
    for (uint32_t i = 0; i < test_case->step_count && outcome == outcome_pass; i++) {
        outcome = run_step(&test_case->steps[i], vtree_item(tree_of(), steps, i));
        runner_say(outcome == outcome_pass ? "" : " (step ");
        char index[] = {digit_chars[i % 10], ')', 0};
        runner_say(outcome == outcome_pass ? "" : index);
    }
    return outcome;
}

uint32_t runner_nodes_case(const ConformanceCase *test_case) {
    nodes_begin();
    runner_open(test_case);
    const char *expected = test_case->expected != NULL ? test_case->expected : "";
    uint32_t spec = vtree_parse(tree_of(), (const uint8_t *)expected, strlen(expected) & UINT32_MAX);
    uint32_t outcome = spec == 0 ? runner_fail("unreadable node expectation", "") : run_steps(test_case, spec);
    nodes_end();
    return outcome;
}
