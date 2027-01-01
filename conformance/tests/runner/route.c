#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/route.h"
#include "rt/conv.h"

enum { response_bytes = 16384 };

RouteState route_state;

static char response[response_bytes];
static char word[runner_reason_bytes];
static uint32_t values[route_binding_cap];
static bool used_items[route_list_cap];

static const char response_head[] = "{\"version\":\"1.0\",\"agentFunctionResponse\":{\"functionCallId\":\"";

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static void reset(const ConformanceCase *test_case) {
    memset(&route_state, 0, sizeof route_state);
    route_state.route = test_case->route;
    route_state.default_slot = RECORDS_NONE;
    for (uint32_t i = 0; i < records_cap_component; i++) {
        route_state.probe_of[i] = route_probe_cap;
    }
    jui_eval_route_reset(&route_state.routing);
    runner_open(test_case);
}

static uint32_t append(uint32_t used, const uint8_t *bytes, uint32_t length) {
    if (used + length >= response_bytes) {
        return response_bytes;
    }
    memcpy(response + used, bytes, length);
    return used + length;
}

static uint32_t respond(const ConformanceRouteStep *step) {
    if (step->call >= route_state.id_count || route_state.ids[step->call] == 0) {
        return runner_fail("respond names a call the renderer never sent", "");
    }
    VText ident = vtree_text(tree_of(), route_state.ids[step->call]);
    VText answer = vtree_cstring(step->answer);
    uint32_t used = append(0, (const uint8_t *)response_head, sizeof response_head - 1);
    used = append(used, ident.bytes, ident.length);
    used = append(used, (const uint8_t *)"\",", 2);
    used = answer.length > 0 ? append(used, answer.bytes + 1, answer.length - 1) : response_bytes;
    used = append(used, (const uint8_t *)"}", 1);
    if (used >= response_bytes) {
        return runner_fail("the agentFunctionResponse does not fit the runner's buffer", "");
    }
    response[used] = 0;
    route_feed(response);
    return outcome_pass;
}

static void evaluate_step(const ConformanceRouteStep *step, uint32_t first) {
    route_feed(step->message);
    if (step->role == route_as_binding || step->role == route_as_check) {
        VTree *tree = &runner.model.tree;
        uint32_t rule = step->rule == NULL ? 0 : vtree_parse(tree, (const uint8_t *)step->rule, conv_at_most_u32(strlen(step->rule)));
        route_add_binding(first, step->role == route_as_check, rule);
    } else {
        route_start_pipeline(step, first, step->role == route_as_event);
    }
}

static uint32_t act(const ConformanceRouteStep *step, uint32_t first) {
    switch (step->kind) {
    case route_evaluate: evaluate_step(step, first); break;
    case route_respond: return respond(step);
    case route_update: route_feed(step->message); break;
    case route_cancel: jui_eval_route_cancel(&route_state.routing, route_state.surface); break;
    default:
        route_drop_pipelines();
        route_state.deleted = true;
        route_feed(step->message);
        break;
    }
    return outcome_pass;
}

static uint32_t parse(const char *text) {
    return vtree_parse(tree_of(), (const uint8_t *)text, conv_at_most_u32(strlen(text)));
}

static bool listed_once(const uint32_t *list, uint32_t count, uint32_t wanted) {
    for (uint32_t i = 0; i < count; i++) {
        if (!used_items[i] && vtree_equal(tree_of(), list[i], wanted)) {
            used_items[i] = true;
            return true;
        }
    }
    return false;
}

static bool same_list(const uint32_t *list, uint32_t count, const char *expected, bool any_order) {
    memset(used_items, 0, sizeof used_items);
    uint32_t wanted = expected != NULL ? parse(expected) : 0;
    uint32_t length = wanted != 0 ? tree_of()->count[wanted] : 0;
    if (length != count) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t item = vtree_item(tree_of(), wanted, i);
        bool found = any_order ? listed_once(list, count, item) : vtree_equal(tree_of(), list[i], item);
        if (!found) {
            return false;
        }
    }
    return true;
}

static bool same_code(VText actual, VText expected) {
    VText found = vtree_cstring("CATALOG_NOT_FOUND");
    bool catalog = vtree_same_text(expected, vtree_cstring("CATALOG_ERROR")) && vtree_same_text(actual, found);
    return vtree_same_text(actual, expected) || catalog;
}

static bool same_call(uint32_t actual, uint32_t wanted) {
    VTree *tree = tree_of();
    uint32_t expected = vtree_member(tree, wanted, vtree_cstring("functionCallId"));
    if (expected == 0) {
        return true;
    }
    VText ident = vtree_text(tree, vtree_member(tree, actual, vtree_cstring("functionCallId")));
    bool outbound = vtree_same_text(vtree_text(tree, expected), vtree_cstring("$outboundCallId"));
    VText first = route_state.id_count > 0 ? vtree_text(tree, route_state.ids[0]) : vtree_cstring("");
    return vtree_same_text(ident, outbound ? first : vtree_text(tree, expected));
}

static bool error_matches(uint32_t actual, uint32_t wanted) {
    VTree *tree = tree_of();
    VText code = vtree_text(tree, vtree_member(tree, actual, vtree_cstring("code")));
    VText message = vtree_text(tree, vtree_member(tree, actual, vtree_cstring("message")));
    uint32_t expected_message = vtree_member(tree, wanted, vtree_cstring("message"));
    uint32_t expected_code = vtree_member(tree, wanted, vtree_cstring("code"));
    bool coded = expected_code == 0 || same_code(code, vtree_text(tree, expected_code));
    if (!coded || !same_call(actual, wanted)) {
        return false;
    }
    if (expected_message == 0) {
        return true;
    }
    VText text = vtree_text(tree, expected_message);
    uint32_t length = text.length < sizeof word - 1 ? text.length : sizeof word - 1;
    memcpy(word, text.bytes, length);
    word[length] = 0;
    return runner_message_holds(word, message);
}

static bool same_errors(const char *expected) {
    uint32_t wanted = expected != NULL ? parse(expected) : 0;
    uint32_t length = wanted != 0 ? tree_of()->count[wanted] : 0;
    if (length != route_state.error_count) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (!error_matches(route_state.errors[i], vtree_item(tree_of(), wanted, i))) {
            return false;
        }
    }
    return true;
}

static bool same_values(const ConformanceRouteStep *step) {
    for (uint32_t i = 0; i < route_state.binding_count; i++) {
        values[i] = route_state.bindings[i].node;
    }
    bool returned = step->returns == NULL || same_list(route_state.returns, route_state.return_count, step->returns, false);
    return returned && (step->values == NULL || same_list(values, route_state.binding_count, step->values, false));
}

static bool same_data(const char *expected) {
    return expected == NULL || runner_values_match(route_data_node(), expected);
}

static const char *const kind_names[] = {"free", "null", "true", "false", "number", "string", "object", "array", "slot"};
static const char *const told_keys[] = {"@call", "code", "message", "name"};

static void say_node(uint32_t node) {
    VTree *tree = tree_of();
    uint8_t kind = node != 0 ? tree->kind[node] : vtree_free;
    runner_say(kind <= vtree_slot ? kind_names[kind] : "?");
    if (kind == vtree_string) {
        runner_say(" ");
        runner_say_text(vtree_text(tree, node));
    }
    for (uint32_t i = 0; kind == vtree_object && i < sizeof told_keys / sizeof told_keys[0]; i++) {
        uint32_t member = vtree_member(tree, node, vtree_cstring(told_keys[i]));
        if (member != 0 && tree->kind[member] == vtree_string) {
            runner_say(" ");
            runner_say_text(vtree_text(tree, member));
        }
    }
}

static void say_list(const char *label, const uint32_t *list, uint32_t count) {
    runner_say(label);
    for (uint32_t i = 0; i < count; i++) {
        say_node(list[i]);
        runner_say("; ");
    }
}

static uint32_t judge_effects(const ConformanceRouteStep *step);

static uint32_t judge(const ConformanceRouteStep *step) {
    if (!same_list(route_state.sent, route_state.sent_count, step->outbound != NULL ? step->outbound : "[]", step->any_order)) {
        say_list("outbound calls differ: ", route_state.sent, route_state.sent_count);
        return outcome_fail;
    }
    if (!same_errors(step->errors != NULL ? step->errors : "[]")) {
        say_list("errors differ: ", route_state.errors, route_state.error_count);
        return outcome_fail;
    }
    if (!same_values(step)) {
        say_list("values differ: ", values, route_state.binding_count);
        return outcome_fail;
    }
    return judge_effects(step);
}

static uint32_t judge_effects(const ConformanceRouteStep *step) {
    if (!same_list(route_state.actions, route_state.action_count, step->actions != NULL ? step->actions : "[]", false)) {
        say_list("actions differ: ", route_state.actions, route_state.action_count);
        return outcome_fail;
    }
    if (!same_data(step->data)) {
        return runner_fail("the data model differs from the step's", "");
    }
    return route_state.overflow ? runner_fail("the route harness ran out of room", "") : outcome_pass;
}

static const char *const step_names[] = {"step 0: ", "step 1: ", "step 2: ", "step 3: ", "step 4: ",
                                          "step 5: ", "step 6: ", "step 7: ", "step 8: ", "step 9+: "};

static uint32_t run_step(const ConformanceRouteStep *step, uint32_t index, uint32_t first) {
    route_state.sent_count = 0;
    route_state.error_count = 0;
    route_state.action_count = 0;
    route_state.return_count = 0;
    uint32_t outcome = act(step, first);
    route_pump();
    runner.verdict->length = 0;
    runner_say(step_names[index < sizeof step_names / sizeof step_names[0] ? index : sizeof step_names / sizeof step_names[0] - 1]);
    return outcome == outcome_pass ? judge(step) : outcome;
}

uint32_t runner_route_case(const ConformanceCase *test_case) {
    reset(test_case);
    const ConformanceRoute *route = test_case->route;
    for (uint32_t i = 0; i < route->setup_count; i++) {
        route_feed(route->setup[i]);
    }
    route_pump();
    uint32_t first = 0;
    uint32_t outcome = outcome_pass;
    for (uint32_t i = 0; outcome == outcome_pass && i < route->step_count; i++) {
        outcome = run_step(&route->steps[i], i, first);
        first += route->steps[i].kind == route_evaluate ? route->steps[i].probe_count : 0;
    }
    if (outcome == outcome_pass) {
        runner.verdict->length = 0;
        runner.verdict->text[0] = 0;
    }
    return outcome;
}
