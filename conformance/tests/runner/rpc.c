#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "conformance/tests/runner/route.h"

enum { rpc_record_words = 2048, rpc_program_bytes = 8192 };

static uint64_t record_words[rpc_record_words];
static uint8_t program_bytes[rpc_program_bytes];
static RecordsProgramWriter rpc_program;
static uint32_t text_length(const char *text) {
    return text == NULL ? 0 : strlen(text) & UINT32_MAX;
}

static void put_op(const ConformanceOp *operation) {
    if (operation->code == records_op_string || operation->code == records_op_path) {
        records_program_text(&rpc_program, operation->code, (const uint8_t *)operation->text, text_length(operation->text));
    } else if (operation->code == records_op_number) {
        records_program_number(&rpc_program, operation->number);
    } else {
        records_program_emit(&rpc_program, operation->code, operation->count, 0);
    }
}

static uint32_t build_program(const ConformanceProgram *program) {
    records_program_reset(&rpc_program);
    for (uint32_t i = 0; i < program->op_count; i++) {
        put_op(&program->ops[i]);
    }
    if (program->function != NULL) {
        records_program_text(&rpc_program, records_op_call, (const uint8_t *)program->function, text_length(program->function));
        records_program_resolve(&rpc_program, RECORDS_NO_CATALOG, RECORDS_NONE);
    }
    return records_program_finish(&rpc_program, program_bytes, sizeof program_bytes);
}

static JuiExpr rpc_machine;
static const uint8_t agent_secret[] = "AGENT_OK";

static bool called_as(const JuiExpr *expr, const char *name) {
    uint32_t length = strlen(name) & UINT32_MAX;
    return expr->called.length == length && memcmp(expr->called.bytes, name, length) == 0;
}

static JuiExprStatus double_answer(JuiExpr *expr) {
    JuiValue secret;
    memset(&secret, 0, sizeof secret);
    secret.type = jui_type_string;
    secret.text.bytes = agent_secret;
    secret.text.length = sizeof agent_secret - 1;
    if (called_as(expr, "echoArgs")) {
        return jui_expr_answer(expr, expr->arguments);
    }
    return called_as(expr, "agentSecret") ? jui_expr_answer(expr, secret) : jui_expr_unknown_function;
}

static uint32_t evaluate_call(const RecordsFunctionCall *call) {
    const JuiData *data = runner_shadow_data();
    uint32_t context = call->surface < records_cap_surface ? jui_data_root(data, call->surface) : jui_data_none;
    JuiExprInput input = {{records_span_bytes(&call->header, call->program), call->program.length}, data, context, jui_expr_no_item};
    JuiValue value;
    JuiExprStatus status = jui_expr_start(&rpc_machine, input);
    bool calling = status == jui_expr_ok;
    for (uint32_t i = 0; calling && i <= records_cap_program_ops; i++) {
        status = jui_expr_resume(&rpc_machine, input, &value);
        calling = status == jui_expr_call;
        status = calling ? double_answer(&rpc_machine) : status;
        calling = calling && status == jui_expr_ok;
    }
    JuiSpace space = {program_bytes, sizeof program_bytes};
    return status == jui_expr_ok ? jui_expr_constant(&rpc_machine, data, value, space) : 0;
}

static uint32_t answer_value(const ConformanceRpc *rpc) {
    if (rpc->mock_error != NULL) {
        return 0;
    }
    const RecordsFunctionCall *call = runner_shadow_call();
    return rpc->evaluate ? (call == NULL ? 0 : evaluate_call(call)) : build_program(&rpc->mock);
}

static bool receive(RecordsWriter *writer) {
    uint32_t length = records_writer_finish(writer);
    uint32_t used = length == 0 ? 0 : protocol_receive(&runner.protocol, (const uint8_t *)record_words, length);
    runner_drain();
    return length > 0 && used == length;
}

static uint32_t take_line(void) {
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&runner.protocol, &length);
    uint32_t end = 0;
    while (end < length && json[end] != '\n') {
        end++;
    }
    uint32_t root = length > 0 ? vtree_parse(&runner.model.tree, json, end) : 0;
    protocol_json_drained(&runner.protocol, length);
    return root;
}

static uint32_t count_results(void) {
    const VTree *tree = &runner.model.tree;
    uint32_t count = 0;
    for (uint32_t item = tree->first[runner.model.results]; item != 0; item = tree->next[item]) {
        count++;
    }
    return count;
}

static uint32_t last_result(void) {
    uint32_t count = count_results();
    return count == 0 ? 0 : vtree_item(&runner.model.tree, runner.model.results, count - 1);
}

static bool answer_call(const ConformanceRpc *rpc) {
    VTree *tree = &runner.model.tree;
    uint32_t request = vtree_item(tree, runner.model.calls, 0);
    VText call_id = vtree_text(tree, vtree_member(tree, request, vtree_cstring("functionCallId")));
    uint32_t value_length = answer_value(rpc);
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)record_words, sizeof record_words, 1);
    RecordsFunctionResult *result = request == 0 ? NULL : records_writer_start(&writer, records_kind_function_result, 0);
    if (result == NULL) {
        return false;
    }
    result->code = rpc->mock_error != NULL ? records_code_execution_error : 0;
    result->call_id = records_writer_tail(&writer, call_id.bytes, call_id.length);
    result->value = records_writer_tail(&writer, program_bytes, value_length);
    result->message = records_writer_tail(&writer, rpc->mock_error, text_length(rpc->mock_error));
    return receive(&writer);
}

static uint32_t inbound_case(const ConformanceRpc *rpc) {
    if (runner_feed(rpc->message)) {
        return runner_fail_node("unexpected error ", runner.error.code);
    }
    if (!answer_call(rpc)) {
        return runner_fail("the protocol did not hand the call to the core", "");
    }
    uint32_t line = take_line();
    return runner_values_match(line, rpc->response) ? outcome_pass : runner_fail_node("response mismatch: ", line);
}

static bool send_call(const ConformanceRpc *rpc) {
    uint32_t length = build_program(&rpc->call);
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)record_words, sizeof record_words, 1);
    RecordsAgentCall *call = length == 0 ? NULL : records_writer_start(&writer, records_kind_agent_call, 0);
    if (call == NULL) {
        return false;
    }
    call->surface = 0;
    call->call_id = records_writer_tail(&writer, rpc->call_id, text_length(rpc->call_id));
    call->program = records_writer_tail(&writer, program_bytes, length);
    return receive(&writer);
}

static uint32_t expect_refusal(const ConformanceRpc *rpc, const char *what) {
    uint32_t before = count_results();
    if (!send_call(rpc) || take_line() != 0) {
        return runner_fail(what, " call was sent to the agent");
    }
    VTree *tree = &runner.model.tree;
    uint32_t result = last_result();
    VText call_id = vtree_text(tree, vtree_member(tree, result, vtree_cstring("functionCallId")));
    bool refused = count_results() == before + 1 && vtree_member(tree, result, vtree_cstring("error")) != 0;
    return refused && vtree_same_text(call_id, vtree_cstring(rpc->call_id)) ? outcome_pass : runner_fail(what, " call was not refused");
}

static uint32_t after_call(const ConformanceRpc *rpc) {
    if (rpc->after == rpc_after_cancel && runner_feed(rpc->cancel)) {
        return runner_fail_node("unexpected error ", runner.error.code);
    }
    if (rpc->after == rpc_after_dispose) {
        protocol_close_surfaces(&runner.protocol);
        runner_drain();
    }
    if (runner.protocol.calls.used != 0) {
        return runner_fail("the pending call survived ", rpc->after == rpc_after_cancel ? "the cancel" : "the dispose");
    }
    return rpc->after == rpc_after_dispose ? expect_refusal(rpc, "a disposed") : outcome_pass;
}

static uint32_t inbound_answer(const ConformanceRpc *rpc) {
    uint32_t before = count_results();
    if (runner_feed(rpc->inbound)) {
        return runner_fail_node("unexpected error ", runner.error.code);
    }
    if (rpc->late) {
        return count_results() == before ? outcome_pass : runner_fail("a late answer reached the core", "");
    }
    VTree *tree = &runner.model.tree;
    uint32_t result = count_results() == before + 1 ? last_result() : 0;
    VText call_id = vtree_text(tree, vtree_member(tree, result, vtree_cstring("functionCallId")));
    if (result == 0 || !vtree_same_text(call_id, vtree_cstring(rpc->call_id))) {
        return runner_fail("no result for call ", rpc->call_id);
    }
    uint32_t value = vtree_member(tree, result, vtree_cstring("value"));
    return runner_values_match(value, rpc->result) ? outcome_pass : runner_fail_node("result mismatch: ", value);
}

static uint32_t outbound_case(const ConformanceRpc *rpc) {
    if (!send_call(rpc)) {
        return runner_fail("the protocol did not take the agent_call record", "");
    }
    uint32_t line = take_line();
    if (!runner_values_match(line, rpc->outbound)) {
        return runner_fail_node("callAgentFunction mismatch: ", line);
    }
    if (rpc->second) {
        return expect_refusal(rpc, "a duplicate");
    }
    uint32_t outcome = rpc->after != rpc_after_none ? after_call(rpc) : outcome_pass;
    return outcome == outcome_pass && rpc->inbound != NULL ? inbound_answer(rpc) : outcome;
}

uint32_t runner_rpc_case(const ConformanceCase *test_case) {
    runner_open(test_case);
    for (uint32_t i = 0; i < test_case->step_count; i++) {
        for (uint32_t j = 0; j < test_case->steps[i].message_count; j++) {
            if (runner_feed(test_case->steps[i].messages[j])) {
                return runner_fail_node("setup failed: ", runner.error.code);
            }
        }
    }
    const ConformanceRpc *rpc = test_case->rpc;
    return rpc->message != NULL ? inbound_case(rpc) : outbound_case(rpc);
}
