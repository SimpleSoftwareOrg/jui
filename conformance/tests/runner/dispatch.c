#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "rt/conv.h"

enum { dispatch_record_words = 4096, dispatch_line_bytes = 4096, dispatch_time_ms = 1 };

static uint32_t record_words[dispatch_record_words];
static char line_text[dispatch_line_bytes];

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static uint32_t member(uint32_t object, const char *key) {
    return object == 0 ? 0 : vtree_member(tree_of(), object, vtree_cstring(key));
}

static uint32_t slot_of(uint32_t node) {
    for (uint32_t slot = 0; node != 0 && slot < records_cap_component; slot++) {
        if (runner.model.component[slot] == node) {
            return slot;
        }
    }
    return RECORDS_NONE;
}

static bool feed_all(const ConformanceStep *step) {
    bool failed = false;
    for (uint32_t i = 0; !failed && i < step->message_count; i++) {
        failed = runner_feed(step->messages[i]);
    }
    return failed;
}

static uint32_t item_of(VText path) {
    uint32_t start = path.length;
    while (start > 0 && path.bytes[start - 1] >= '0' && path.bytes[start - 1] <= '9') {
        start--;
    }
    uint32_t item = 0;
    for (uint32_t i = start; i < path.length; i++) {
        item = item * 10 + (uint32_t)(path.bytes[i] - '0');
    }
    return start < path.length && start > 0 && path.bytes[start - 1] == '/' ? item : UINT32_MAX;
}

static uint32_t locate(uint32_t spec, RunnerScope *scope) {
    VTree *tree = tree_of();
    scope->surface = model_surface(&runner.model, vtree_text(tree, member(spec, "surface")));
    scope->path = vtree_text(tree, member(spec, "scope"));
    scope->item = item_of(scope->path);
    uint32_t node = scope->surface == RECORDS_NONE ? 0 : model_component(&runner.model, scope->surface, vtree_text(tree, member(spec, "source")));
    return slot_of(node);
}

static void clear_json(void) {
    uint32_t length = 0;
    (void)protocol_json(&runner.protocol, &length);
    protocol_json_drained(&runner.protocol, length);
}

static bool send_action(uint32_t surface, uint32_t slot, JuiBytes payload) {
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)record_words, sizeof record_words, 1);
    RecordsAction *record = records_writer_start(&writer, records_kind_action, 0);
    if (record == NULL) {
        return false;
    }
    record->surface = surface;
    record->component = slot;
    record->input = 0;
    record->flags = 0;
    record->digest = 0;
    record->time = dispatch_time_ms;
    record->payload = records_writer_tail(&writer, payload.bytes, payload.length);
    uint32_t length = records_writer_finish(&writer);
    uint32_t used = length == 0 ? 0 : protocol_receive(&runner.protocol, (const uint8_t *)record_words, length);
    runner_drain();
    return length > 0 && used == length;
}

static uint32_t take_line(void) {
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&runner.protocol, &length);
    uint32_t end = 0;
    while (end < length && end + 1 < dispatch_line_bytes && json[end] != '\n') {
        end++;
    }
    memcpy(line_text, json, end);
    line_text[end] = 0;
    uint32_t root = end > 0 ? vtree_parse(tree_of(), json, end) : 0;
    protocol_json_drained(&runner.protocol, length);
    return root;
}

static bool member_holds(uint32_t action, uint32_t wanted) {
    VTree *tree = tree_of();
    VText key = vtree_key(tree, wanted);
    if (vtree_same_text(key, vtree_cstring("timestampIso8601"))) {
        uint32_t stamp = member(action, "timestamp");
        return stamp != 0 && tree->kind[stamp] == vtree_string;
    }
    uint32_t found = vtree_member(tree, action, key);
    return tree->kind[wanted] == vtree_null ? found == 0 : found != 0 && vtree_equal(tree, found, wanted);
}

static uint32_t judge(uint32_t line, uint32_t wanted) {
    VTree *tree = tree_of();
    uint32_t action = member(line, "action");
    if (action == 0) {
        return runner_fail("no action message: ", line_text);
    }
    for (uint32_t key = tree->first[wanted]; key != 0; key = tree->next[key]) {
        if (!member_holds(action, key)) {
            runner_say("dispatched action differs at ");
            runner_say_text(vtree_key(tree, key));
            return runner_fail(": ", line_text);
        }
    }
    return outcome_pass;
}

static bool wants_refusal(uint32_t spec) {
    uint32_t refused = member(spec, "refused");
    return refused != 0 && tree_of()->kind[refused] == vtree_true;
}

static uint32_t held_metadata(uint32_t spec) {
    VTree *tree = tree_of();
    uint32_t metadata = member(spec, "metadata");
    VText text = metadata != 0 && tree->kind[metadata] == vtree_string ? vtree_text(tree, metadata) : (VText){NULL, 0};
    return protocol_action_metadata(&runner.protocol, 0, text.bytes, text.length);
}

static uint32_t metadata_outcome(uint32_t spec) {
    uint32_t code = held_metadata(spec);
    if (wants_refusal(spec)) {
        return code != 0 ? outcome_skipped : runner_fail("the protocol accepted dispatch metadata the case expects refused", "");
    }
    return code == 0 ? outcome_pass : runner_fail("the protocol refused the dispatch metadata", "");
}

static uint32_t dispatch(uint32_t spec) {
    RunnerScope scope;
    uint32_t slot = locate(spec, &scope);
    uint32_t event = slot == RECORDS_NONE ? 0 : member(member(runner.model.component[slot], "action"), "event");
    if (event == 0) {
        return runner_fail("no event action on the source component", "");
    }
    JuiBytes payload;
    uint32_t outcome = runner_payload(&scope, &payload);
    clear_json();
    uint32_t held = outcome == outcome_pass ? metadata_outcome(spec) : outcome_pass;
    if (held != outcome_pass) {
        return held == outcome_skipped ? outcome_pass : held;
    }
    if (outcome == outcome_pass && !send_action(scope.surface, slot, payload)) {
        return runner_fail("the protocol refused the action record", "");
    }
    return outcome == outcome_pass ? judge(take_line(), member(spec, "dispatched")) : outcome;
}

uint32_t runner_invoke(uint32_t surface, VText ident, uint32_t spec) {
    RunnerScope scope = {surface, {NULL, 0}, UINT32_MAX};
    uint32_t slot = slot_of(surface == RECORDS_NONE ? 0 : model_component(&runner.model, surface, ident));
    if (slot == RECORDS_NONE) {
        return runner_fail("no component to invoke", "");
    }
    JuiBytes payload;
    uint32_t outcome = runner_payload(&scope, &payload);
    clear_json();
    outcome = outcome == outcome_pass ? metadata_outcome(spec) : outcome;
    if (outcome == outcome_pass && !send_action(surface, slot, payload)) {
        return runner_fail("the protocol refused the action record", "");
    }
    return outcome == outcome_pass ? judge(take_line(), member(spec, "dispatched")) : outcome;
}

uint32_t runner_dispatch_case(const ConformanceCase *test_case) {
    runner_open(test_case);
    if (feed_all(&test_case->steps[0])) {
        return runner_fail_node("unexpected error ", runner.error.code);
    }
    const char *expected = test_case->expected != NULL ? test_case->expected : "";
    uint32_t spec = vtree_parse(tree_of(), (const uint8_t *)expected, conv_at_most_u32(strlen(expected)));
    return spec == 0 ? runner_fail("unreadable dispatch expectation", "") : dispatch(spec);
}
