#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "conformance/tests/runner/route.h"
#include "rt/conv.h"

enum { message_bytes = 4096, rendered_bytes = 2048, refusal_bytes = 256 };

static Protocol second;
static JuiExpr nested;
static char message[message_bytes];
static uint32_t message_used;
static uint8_t compiled[records_cap_record_bytes];
static uint8_t rendered[rendered_bytes];
static char refusal[refusal_bytes];
static uint32_t refusal_length;
static const ProtocolCatalog *const *case_catalogs;
static uint32_t case_catalog_count;
static const uint8_t agent_secret[] = "AGENT_OK";
static const uint8_t tag_prefix[] = "tagged:";

void runner_template_open(const ConformanceCase *test_case) {
    case_catalogs = test_case->catalogs;
    case_catalog_count = test_case->catalog_count;
    refusal_length = 0;
}

JuiBytes runner_template_refusal(void) {
    JuiBytes text = {(const uint8_t *)refusal, refusal_length};
    return text;
}

bool runner_called(const JuiExpr *expr, const char *name) {
    uint32_t length = conv_at_most_u32(strlen(name));
    return expr->called.length == length && memcmp(expr->called.bytes, name, length) == 0;
}

static JuiBytes word_of(const char *text) {
    JuiBytes bytes = {(const uint8_t *)text, conv_at_most_u32(strlen(text))};
    return bytes;
}

static void put(JuiBytes bytes) {
    for (uint32_t i = 0; i < bytes.length && message_used + 1 < message_bytes; i++) {
        message[message_used] = (char)bytes.bytes[i];
        message_used++;
    }
}

static void put_escaped(JuiBytes text) {
    static const char hex[] = "0123456789abcdef";
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t byte = text.bytes[i];
        char escape[] = {'\\', 'u', '0', '0', hex[byte >> 4], hex[byte & 15]};
        JuiBytes plain = {&text.bytes[i], 1};
        JuiBytes coded = {(const uint8_t *)escape, sizeof escape};
        put(byte < 0x20 || byte == '"' || byte == '\\' ? coded : plain);
    }
}

static JuiBytes catalog_name(uint32_t slot) {
    const ProtocolCatalogs *catalogs = &runner.protocol.catalogs;
    JuiBytes name = {NULL, 0};
    if (slot < catalogs->count) {
        name.bytes = catalogs->names[slot];
        name.length = catalogs->name_lengths[slot];
    }
    return name;
}

static void write_message(JuiBytes value, JuiBytes catalog) {
    message_used = 0;
    put(word_of("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"template\",\"catalogId\":\"basic\",\"components\":[{\"id\":"
                "\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"catalogId\":\""));
    put_escaped(catalog);
    put(word_of("\",\"args\":{\"value\":\""));
    put_escaped(value);
    put(word_of("\"}}}]}}\n"));
}

static uint32_t keep_program(const uint8_t *records, uint32_t length) {
    uint32_t kept = 0;
    uint32_t place = 0;
    uint32_t size = length > 0 ? records_check(records, length) : 0;
    while (size > 0) {
        const RecordsProperty *property = (const void *)(records + place);
        bool program = property->header.kind == records_kind_property && property->value == records_value_program;
        if (program && property->text.length <= sizeof compiled) {
            memcpy(compiled, records_span_bytes(&property->header, property->text), property->text.length);
            kept = property->text.length;
        }
        place += size;
        size = place < length ? records_check(records + place, length - place) : 0;
    }
    return kept;
}

static uint32_t compile(JuiBytes value, JuiBytes catalog) {
    ProtocolConfig config = {false, case_catalogs, case_catalog_count};
    protocol_open(&second, &config);
    write_message(value, catalog);
    uint32_t done = 0;
    for (uint32_t stalls = 0; done < message_used && stalls < runner_stall_limit; stalls++) {
        uint32_t used = protocol_feed(&second, (const uint8_t *)message + done, message_used - done);
        stalls = used > 0 ? 0 : stalls;
        done += used;
    }
    (void)protocol_feed(&second, (const uint8_t *)message, 0);
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&second, &length);
    return keep_program(records, length);
}

static bool refuse(const ProtocolCatalog *catalog, const RecordsOp *call) {
    bool agent = (catalog->functions[call->index].flags & catalog_function_agent) != 0;
    if (agent) {
        return false;
    }
    const char *name = catalog->strings + catalog->functions[call->index].name;
    message_used = 0;
    put(word_of("Function '"));
    put(word_of(name));
    put(word_of("' cannot be called by agent (allowedCallers is rendererOnly)."));
    memcpy(refusal, message, message_used);
    refusal_length = message_used;
    return true;
}

static bool refused(uint32_t length) {
    RecordsOp call;
    bool found = false;
    for (uint32_t i = 0; !found && records_program_op(compiled, length, i, &call); i++) {
        const ProtocolCatalog *catalog = call.count < second.catalogs.count ? second.catalogs.table[call.count] : NULL;
        bool resolved = call.code == records_op_call && catalog != NULL && call.index < catalog->function_count;
        found = resolved && refuse(catalog, &call);
    }
    return found;
}

static JuiValue text_value(const uint8_t *bytes, uint32_t length) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = jui_type_string;
    value.text.bytes = bytes;
    value.text.length = length;
    return value;
}

static JuiValue argument(const JuiExpr *expr, const JuiData *data) {
    JuiValue value = jui_expr_key(expr, data, expr->arguments, word_of("value"));
    if (value.type == jui_type_node) {
        jui_expr_at(data, value.node, &value);
    }
    return value;
}

static JuiExprStatus tag_value(JuiExpr *expr, const JuiData *data) {
    JuiBytes text;
    JuiExprStatus status = jui_expr_text(expr, argument(expr, data), &text);
    uint32_t length = sizeof tag_prefix - 1 + text.length;
    if (status != jui_expr_ok || length > sizeof rendered) {
        return status != jui_expr_ok ? status : jui_expr_full;
    }
    memcpy(rendered, tag_prefix, sizeof tag_prefix - 1);
    memcpy(rendered + sizeof tag_prefix - 1, text.bytes, text.length);
    return jui_expr_answer(expr, text_value(rendered, length));
}

JuiExprStatus runner_leaf_double(JuiExpr *expr, const JuiData *data) {
    if (runner_called(expr, "echoArgs")) {
        return jui_expr_answer(expr, expr->arguments);
    }
    if (runner_called(expr, "tagValue")) {
        return tag_value(expr, data);
    }
    bool secret = runner_called(expr, "agentSecret");
    return secret ? jui_expr_answer(expr, text_value(agent_secret, sizeof agent_secret - 1)) : jui_eval_answer(expr, data);
}

static JuiExprStatus evaluate(JuiExprInput input, JuiValue *value) {
    JuiExprStatus status = jui_expr_start(&nested, input);
    bool calling = status == jui_expr_ok;
    for (uint32_t i = 0; calling && i <= records_cap_program_ops; i++) {
        status = jui_expr_resume(&nested, input, value);
        calling = status == jui_expr_call;
        status = calling ? runner_leaf_double(&nested, input.data) : status;
        calling = calling && status == jui_expr_ok;
    }
    return status;
}

static JuiExprStatus answer_text(JuiExpr *expr, JuiValue value) {
    JuiBytes text;
    JuiExprStatus status = jui_expr_text(&nested, value, &text);
    if (status != jui_expr_ok || text.length > sizeof rendered) {
        return status != jui_expr_ok ? status : jui_expr_full;
    }
    memmove(rendered, text.bytes, text.length);
    return jui_expr_answer(expr, text_value(rendered, text.length));
}

JuiExprStatus runner_template_answer(JuiExpr *expr, JuiExprInput input) {
    JuiValue value = argument(expr, input.data);
    uint32_t length = value.type == jui_type_string ? compile(value.text, catalog_name(expr->called_catalog)) : 0;
    if (length == 0 || refused(length)) {
        return jui_expr_invalid;
    }
    JuiExprInput inner = {{compiled, length}, input.data, input.context, input.index};
    JuiValue result;
    JuiExprStatus status = evaluate(inner, &result);
    return status == jui_expr_ok ? answer_text(expr, result) : status;
}
