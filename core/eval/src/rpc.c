#include <stddef.h>
#include <string.h>

#include "route.h"

enum { answer_bytes = 2048 };

static uint8_t answer[answer_bytes];

static JuiBytes call_bytes(const RecordsFunctionCall *call, RecordsSpan span) {
    JuiBytes bytes = {records_span_bytes(&call->header, span), span.length};
    return bytes;
}

static uint32_t failure_code(JuiExprStatus status) {
    return status == jui_expr_unknown_function ? records_code_invalid_function_call : records_code_execution_error;
}

static bool write_result(RecordsWriter *writer, const RecordsFunctionCall *call, uint32_t code, JuiBytes value) {
    RecordsFunctionResult *result = records_writer_start(writer, records_kind_function_result, call->header.sequence);
    if (result == NULL) {
        return false;
    }
    JuiBytes ident = call_bytes(call, call->call_id);
    JuiBytes reason = jui_eval_reason();
    result->code = code;
    result->call_id = records_writer_tail(writer, ident.bytes, ident.length);
    result->value = records_writer_tail(writer, value.bytes, code == 0 ? value.length : 0);
    result->message = records_writer_tail(writer, reason.bytes, code == 0 ? 0 : reason.length);
    return records_writer_finish(writer) > 0;
}

uint32_t jui_eval_rpc(JuiExpr *expr, const JuiData *data, const RecordsFunctionCall *call, RecordsWriter *writer) {
    uint32_t context = call->surface < records_cap_surface ? jui_data_root(data, call->surface) : jui_data_none;
    JuiExprInput input = {call_bytes(call, call->program), data, context, jui_expr_no_item};
    JuiValue value;
    JuiExprStatus status = jui_eval(expr, input, &value);
    JuiSpace space = {answer, sizeof answer};
    JuiBytes constant = {answer, status == jui_expr_ok ? jui_expr_constant_raw(expr, data, &value, &space) : 0};
    if (status == jui_expr_ok && constant.length == 0) {
        eval_note_reset("The function result is too large", constant);
        status = jui_expr_full;
    }
    uint32_t code = status == jui_expr_ok ? 0 : failure_code(status);
    return write_result(writer, call, code, constant) ? 1 : 0;
}
