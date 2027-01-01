#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "rt/conv.h"

Runner runner;

static const uint8_t newline[] = "\n";

void runner_say(const char *text) {
    runner_say_text(vtree_cstring(text));
}

void runner_say_text(VText text) {
    ConformanceVerdict *verdict = runner.verdict;
    uint32_t room = runner_reason_bytes - 1 - verdict->length;
    uint32_t length = text.length < room ? text.length : room;
    if (length > 0) {
        memcpy(verdict->text + verdict->length, text.bytes, length);
    }
    verdict->length += length;
    verdict->text[verdict->length] = 0;
}

uint32_t runner_fail(const char *text, const char *detail) {
    runner_say(text);
    runner_say(detail);
    return outcome_fail;
}

uint32_t runner_fail_node(const char *text, uint32_t node) {
    runner_say(text);
    if (node != 0) {
        runner_say_text(vtree_text(&runner.model.tree, node));
    }
    return outcome_fail;
}

void runner_drain(void) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&runner.protocol, &length);
    (void)model_fold(&runner.model, records, length);
    runner_shadow_fold(records, length);
    runner_nodes_fold(records, length);
    protocol_records_drained(&runner.protocol, length);
}

static uint32_t line_length(const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (bytes[i] == '\n') {
            return i + 1;
        }
    }
    return length;
}

static void take_error(const uint8_t *json, uint32_t length) {
    VTree *tree = &runner.model.tree;
    uint32_t root = vtree_parse(tree, json, line_length(json, length));
    uint32_t body = vtree_member(tree, root, vtree_cstring("error"));
    uint32_t response = vtree_member(tree, root, vtree_cstring("rendererFunctionResponse"));
    body = body != 0 ? body : vtree_member(tree, response, vtree_cstring("error"));
    runner.error.present = true;
    runner.error.code = vtree_member(tree, body, vtree_cstring("code"));
    runner.error.surface = vtree_member(tree, body, vtree_cstring("surfaceId"));
    runner.error.path = vtree_member(tree, body, vtree_cstring("path"));
    runner.error.call = vtree_member(tree, response != 0 ? response : body, vtree_cstring("functionCallId"));
    runner.error.message = vtree_member(tree, body, vtree_cstring("message"));
}

static void read_errors(void) {
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&runner.protocol, &length);
    if (length > 0 && !runner.error.present) {
        take_error(json, length);
    }
    protocol_json_drained(&runner.protocol, length);
}

static void push_bytes(const uint8_t *bytes, uint32_t length) {
    uint32_t done = 0;
    uint32_t stalls = 0;
    while (done < length && stalls < runner_stall_limit) {
        uint32_t used = protocol_feed(&runner.protocol, bytes + done, length - done);
        stalls = used == 0 ? stalls + 1 : 0;
        done += used;
        runner_drain();
        read_errors();
    }
}

bool runner_feed(const char *message) {
    runner.error.present = false;
    push_bytes((const uint8_t *)message, conv_at_most_u32(strlen(message)));
    push_bytes(newline, 1);
    (void)protocol_feed(&runner.protocol, newline, 0);
    runner_drain();
    read_errors();
    return runner.error.present;
}

void runner_open(const ConformanceCase *test_case) {
    ProtocolConfig config = {test_case->strict, test_case->catalogs, test_case->catalog_count};
    model_open(&runner.model);
    runner_shadow_open();
    protocol_open(&runner.protocol, &config);
    runner.allowed = runner.protocol.allowed;
    runner.error.present = false;
    runner_drain();
}

static uint32_t model_health(void) {
    if (runner.model.tree.failed) {
        return runner_fail("the reference model ran out of room", "");
    }
    return runner.model.refused > 0 ? runner_fail("the reference model refused a record", "") : outcome_pass;
}

static bool add_catalogs(const ConformanceStep *step) {
    runner.error.present = false;
    if (step->catalogs == NULL) {
        return false;
    }
    uint32_t code = protocol_add_catalogs(&runner.protocol, step->catalogs, step->catalog_count);
    if (code == 0) {
        return false;
    }
    VText name = vtree_cstring(code < records_code_count ? records_code_names[code] : "");
    runner.error.present = true;
    runner.error.code = vtree_add_text(&runner.model.tree, vtree_string, name);
    runner.error.surface = 0;
    runner.error.path = 0;
    runner.error.call = 0;
    runner.error.message = 0;
    return true;
}

static bool run_messages(const ConformanceStep *step) {
    if (add_catalogs(step)) {
        return true;
    }
    for (uint32_t i = 0; i < step->message_count; i++) {
        if (runner_feed(step->messages[i])) {
            return true;
        }
    }
    return false;
}

static uint32_t unexpected_error(void) {
    (void)runner_fail_node("unexpected error ", runner.error.code);
    return runner_fail_node(" at ", runner.error.path);
}

static uint32_t refused(const ConformanceStep *step) {
    bool direct = step->value_count > 0 && step->values[0].call != NULL;
    bool schema = vtree_same_text(vtree_text(&runner.model.tree, runner.error.code), vtree_cstring("VALIDATION_FAILED"));
    return direct && schema ? runner_refused_values(step) : unexpected_error();
}

static uint32_t judge_expected(const ConformanceStep *step, bool failed) {
    if (!failed && step->value_count > 0) {
        return runner_match_values(step);
    }
    return failed ? runner_match_error(step->error) : runner_fail("expected an error, none was reported", "");
}

static uint32_t run_message_step(const ConformanceStep *step) {
    runner.protocol.allowed = step->allowed >= 0 ? (uint32_t)step->allowed : runner.allowed;
    bool failed = run_messages(step);
    runner.protocol.allowed = runner.allowed;
    runner_rows_settle();
    if (step->error != NULL) {
        return judge_expected(step, failed);
    }
    if (failed) {
        return runner_early_refusal(step) ? outcome_pass : refused(step);
    }
    uint32_t outcome = model_health();
    for (uint32_t i = 0; outcome == outcome_pass && i < step->surface_count; i++) {
        outcome = runner_match_surface(&step->surfaces[i]);
    }
    return outcome == outcome_pass ? runner_match_values(step) : outcome;
}

uint32_t runner_message_case(const ConformanceCase *test_case) {
    runner_rows_open(test_case);
    runner_open(test_case);
    uint32_t outcome = outcome_pass;
    for (uint32_t i = 0; outcome == outcome_pass && i < test_case->step_count; i++) {
        outcome = run_message_step(&test_case->steps[i]);
    }
    runner_rows_close();
    return outcome;
}

static uint32_t match_capability(uint32_t actual, uint32_t wanted, const uint8_t *line) {
    VTree *tree = &runner.model.tree;
    VText key = vtree_key(tree, wanted);
    uint32_t found = vtree_member(tree, actual, key);
    bool absent = tree->kind[wanted] == vtree_null;
    if (absent ? found == 0 : found != 0 && vtree_equal(tree, found, wanted)) {
        return outcome_pass;
    }
    runner_say(absent ? "capabilities should not hold " : "capabilities mismatch at ");
    runner_say_text(key);
    return runner_fail(": ", (const char *)line);
}

static uint32_t run_capabilities_case(const ConformanceCase *test_case) {
    static uint8_t line[runner_capabilities_bytes];
    ProtocolConfig config = {test_case->strict, test_case->catalogs, test_case->catalog_count};
    uint32_t length = protocol_capabilities(&config, line, sizeof line - 1);
    line[length] = 0;
    VTree *tree = &runner.model.tree;
    model_open(&runner.model);
    uint32_t actual = vtree_parse(tree, line, length);
    uint32_t wanted = vtree_parse(tree, (const uint8_t *)test_case->expected, conv_at_most_u32(strlen(test_case->expected)));
    if (actual == 0 || wanted == 0 || tree->kind[actual] != vtree_object) {
        return runner_fail("capabilities are not one JSON object: ", (const char *)line);
    }
    uint32_t outcome = outcome_pass;
    for (uint32_t member = tree->first[wanted]; outcome == outcome_pass && member != 0; member = tree->next[member]) {
        outcome = match_capability(actual, member, line);
    }
    return outcome;
}

typedef uint32_t (*CaseRunner)(const ConformanceCase *test_case);

static const CaseRunner case_runners[] = {
    [action_messages] = runner_message_case,     [action_data] = runner_data_case,       [action_capabilities] = run_capabilities_case,
    [action_renderer_data_model] = runner_renderer_case, [action_rpc] = runner_rpc_case, [action_scaling] = runner_scaling_case,
    [action_catalog] = runner_catalog_case, [action_route] = runner_route_case, [action_dispatch] = runner_dispatch_case,
    [action_nodes] = runner_nodes_case,
};

static uint32_t run_case(const ConformanceCase *test_case) {
    if (test_case->status != case_run) {
        runner_say(test_case->reason != NULL ? test_case->reason : "");
        return test_case->status == case_skipped ? outcome_skipped : outcome_not_implemented;
    }
    bool known = test_case->action < sizeof case_runners / sizeof case_runners[0] && case_runners[test_case->action] != NULL;
    return known ? case_runners[test_case->action](test_case) : runner_message_case(test_case);
}

void runner_run(const ConformanceCase *test_case, ConformanceVerdict *verdict) {
    runner.verdict = verdict;
    verdict->length = 0;
    verdict->text[0] = 0;
    verdict->outcome = run_case(test_case);
}
