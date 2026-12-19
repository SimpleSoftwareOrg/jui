#include <float.h>
#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum {
    frame_group = 0,
    frame_call = 1,
    state_value = 0,
    state_after = 1,
    state_argument = 2,
    pair_bytes = 2,
    escaped_opener_bytes = 3
};

typedef struct {
    uint16_t kind;
    uint16_t name;
    uint16_t name_length;
    uint16_t count;
} TemplateFrame;

typedef struct {
    Protocol *protocol;
    const uint8_t *text;
    uint32_t base;
    uint32_t length;
    uint32_t place;
    uint32_t catalog;
    uint32_t parts;
    uint32_t depth;
    uint32_t state;
    uint32_t code;
    TemplateFrame *frames;
} Template;

static TemplateFrame template_frames[protocol_template_depth_cap];

static const char *const keywords[] = {"true", "false", "null"};
static const uint32_t keyword_ops[] = {records_op_true, records_op_false, records_op_null};
static const uint32_t keyword_count = sizeof keywords / sizeof keywords[0];

static uint8_t peek(const Template *template, uint32_t ahead) {
    return template->place + ahead < template->length ? template->text[template->place + ahead] : 0;
}

static bool starts(const Template *template, const char *text) {
    uint32_t length = text_size(text);
    return template->length - template->place >= length && memcmp(template->text + template->place, text, length) == 0;
}

static bool ascii_continues(uint8_t byte) {
    bool letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
    return letter || (byte >= '0' && byte <= '9') || byte == '_';
}

static uint32_t identifier_size(const Template *template, uint32_t place, uint32_t wanted) {
    uint32_t size = 0;
    uint32_t length = place < template->length ? template->length - place : 0;
    uint32_t kind = xid_class(template->text + place, length, &size);
    return kind >= wanted && kind != xid_none ? size : 0;
}

static bool digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

static void skip_space(Template *template) {
    uint8_t byte = peek(template, 0);
    while (byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r') {
        template->place++;
        byte = peek(template, 0);
    }
}

static void fail_with(Template *template, uint32_t code, const char *message) {
    static const uint8_t value_name[] = "value";
    ProtocolText argument = {value_name, sizeof value_name - 1};
    if (template->code == 0) {
        template->code = protocol_fail_value(template->protocol, code, message, &argument);
    }
}

static void fail(Template *template, const char *message) {
    fail_with(template, records_code_validation_failed, message);
}

static void emit_slice(Template *template, uint32_t code, uint32_t start, uint32_t length) {
    RecordsProgramWriter *program = &template->protocol->program;
    records_program_text(program, code, NULL, 0);
    if (!program->failed && length > 0) {
        program->ops[program->op_count - 1].offset = template->base + start;
        program->ops[program->op_count - 1].length = length;
    }
}

static void push(Template *template, uint32_t kind, uint32_t name, uint32_t length) {
    if (template->depth >= protocol_template_depth_cap) {
        fail(template, "Max recursion depth reached in parse");
        return;
    }
    TemplateFrame *frame = &template->frames[template->depth];
    frame->kind = kind & UINT16_MAX;
    frame->name = name & UINT16_MAX;
    frame->name_length = length & UINT16_MAX;
    frame->count = 0;
    template->depth++;
}

static TemplateFrame *top(Template *template) {
    return &template->frames[template->depth - 1];
}

static uint8_t escape_of(uint8_t byte) {
    if (byte == 'n') {
        return '\n';
    }
    if (byte == 't') {
        return '\t';
    }
    return byte == 'r' ? '\r' : byte;
}

static void unescaped(Template *template, uint32_t start, uint32_t length) {
    RecordsProgramWriter *program = &template->protocol->program;
    records_program_text(program, records_op_string, template->text + start, length);
    if (program->failed || length == 0) {
        return;
    }
    RecordsOp *instruction = &program->ops[program->op_count - 1];
    uint8_t *bytes = program->pool + instruction->offset;
    uint32_t kept = 0;
    uint32_t place = 0;
    while (place < length) {
        bool escape = bytes[place] == '\\' && place + 1 < length;
        place += escape ? 1 : 0;
        bytes[kept] = escape ? escape_of(bytes[place]) : bytes[place];
        kept++;
        place++;
    }
    instruction->length = kept;
    program->pool_used = instruction->offset + kept;
}

static void string_literal(Template *template) {
    uint8_t quote = peek(template, 0);
    uint32_t start = template->place + 1;
    bool escaped = false;
    template->place = start;
    while (template->place < template->length && template->text[template->place] != quote) {
        escaped = escaped || template->text[template->place] == '\\';
        template->place += template->text[template->place] == '\\' ? pair_bytes : 1;
    }
    uint32_t end = template->place < template->length ? template->place : template->length;
    template->place = end < template->length ? end + 1 : template->length;
    if (escaped) {
        unescaped(template, start, end - start);
    } else {
        emit_slice(template, records_op_string, start, end - start);
    }
    template->state = state_after;
}

static bool sign(uint8_t byte) {
    return byte == '-' || byte == '+';
}

static bool exponent_mark(uint8_t byte) {
    return byte == 'e' || byte == 'E';
}

static bool number_start(const Template *template) {
    uint32_t signed_start = sign(peek(template, 0)) ? 1 : 0;
    return digit(peek(template, signed_start)) || (peek(template, signed_start) == '.' && digit(peek(template, signed_start + 1)));
}

static void skip_number(Template *template) {
    template->place += sign(peek(template, 0)) ? 1 : 0;
    while (digit(peek(template, 0)) || peek(template, 0) == '.') {
        template->place++;
    }
    if (!exponent_mark(peek(template, 0))) {
        return;
    }
    template->place += sign(peek(template, 1)) ? pair_bytes : 1;
    while (digit(peek(template, 0))) {
        template->place++;
    }
}

static void number_literal(Template *template) {
    uint32_t start = template->place;
    skip_number(template);
    ProtocolText text = {template->text + start, template->place - start};
    if (!number_literal_valid(&text)) {
        fail(template, "Invalid number literal");
        return;
    }
    uint32_t plus = text.bytes[0] == '+' ? 1 : 0;
    text.bytes += plus;
    text.length -= plus;
    double value = number_parse(&text);
    if (!(value >= -DBL_MAX && value <= DBL_MAX)) {
        fail(template, "Number literal is out of range");
        return;
    }
    records_program_number(&template->protocol->program, value);
    template->state = state_after;
}

static bool keyword(Template *template) {
    for (uint32_t i = 0; i < keyword_count; i++) {
        uint32_t length = text_size(keywords[i]);
        if (starts(template, keywords[i]) && identifier_size(template, template->place + length, xid_continue) == 0) {
            records_program_emit(&template->protocol->program, keyword_ops[i], 0, 0);
            template->place += length;
            template->state = state_after;
            return true;
        }
    }
    return false;
}

static bool system_name(Template *template) {
    uint8_t first = peek(template, 1);
    if (!ascii_continues(first) || digit(first)) {
        return false;
    }
    template->place += pair_bytes;
    while (ascii_continues(peek(template, 0))) {
        template->place++;
    }
    return true;
}

static void open_call(Template *template, uint32_t start, uint32_t length) {
    ProtocolText name = {template->text + start, length};
    bool system = template->text[start] == '@';
    if (system ? !text_is(&name, "@index") : !xid_identifier(name.bytes, name.length)) {
        fail_with(template, records_code_validation_failed, system ? "Unknown system function" : "Invalid function name");
        return;
    }
    push(template, frame_call, start, length);
    template->state = state_argument;
}

static uint32_t path_size(const Template *template) {
    uint8_t byte = peek(template, 0);
    bool mark = byte == '/' || byte == '.' || byte == '-';
    return mark ? 1 : identifier_size(template, template->place, xid_continue);
}

static bool scan_token(Template *template) {
    if (peek(template, 0) == '@') {
        bool valid = system_name(template);
        if (!valid) {
            fail(template, "Invalid identifier starting with '@' in expression");
        }
        return valid;
    }
    for (uint32_t size = path_size(template); size > 0; size = path_size(template)) {
        template->place += size;
    }
    return true;
}

static void token(Template *template) {
    uint32_t start = template->place;
    if (!scan_token(template)) {
        return;
    }
    uint32_t length = template->place - start;
    skip_space(template);
    if (peek(template, 0) == '(') {
        template->place++;
        open_call(template, start, length);
        return;
    }
    if (length == 0 || template->text[start] == '@') {
        fail(template, "Unexpected characters in expression");
        return;
    }
    emit_slice(template, records_op_path, start, length);
    template->state = state_after;
}

static void empty_group(Template *template) {
    template->place++;
    template->depth--;
    if (template->depth > 0) {
        emit_slice(template, records_op_string, 0, 0);
        template->state = state_after;
    }
}

static void step_value(Template *template) {
    skip_space(template);
    uint8_t byte = peek(template, 0);
    if (template->place >= template->length) {
        fail(template, "Unclosed interpolation: missing '}'");
    } else if (starts(template, "${")) {
        template->place += pair_bytes;
        push(template, frame_group, 0, 0);
    } else if (byte == '}' && top(template)->kind == frame_group) {
        empty_group(template);
    } else if (byte == '\'' || byte == '"') {
        string_literal(template);
    } else if (number_start(template)) {
        number_literal(template);
    } else if (!keyword(template)) {
        token(template);
    }
}

static void step_after(Template *template) {
    skip_space(template);
    TemplateFrame *frame = top(template);
    if (frame->kind == frame_call) {
        frame->count++;
        template->place += peek(template, 0) == ',' ? 1 : 0;
        template->state = state_argument;
        return;
    }
    if (peek(template, 0) != '}') {
        fail(template, template->place < template->length ? "Unexpected characters at end of expression" : "Unclosed interpolation: missing '}'");
        return;
    }
    template->place++;
    template->depth--;
    template->parts += template->depth == 0 ? 1 : 0;
}

static void resolve_nested(Template *template, const TemplateFrame *frame) {
    Protocol *protocol = template->protocol;
    if (protocol->program.failed || !catalog_usable(protocol, template->catalog)) {
        return;
    }
    const ProtocolCatalog *catalog = catalog_table(protocol, template->catalog);
    RecordsOp *call = &protocol->program.ops[protocol->program.op_count - 1];
    ProtocolText name = {template->text + frame->name, frame->name_length};
    call->count = template->catalog;
    call->index = catalog_function(catalog, &name);
    bool open = (catalog->flags & catalog_open_functions) != 0;
    if (call->index == RECORDS_NONE && !open && protocol->strict) {
        call_refuse(protocol);
        fail_with(template, records_code_validation_failed, "Unrecognized function");
    } else if (call->index != RECORDS_NONE && (catalog->functions[call->index].flags & function_caller(protocol)) == 0) {
        call_refuse(protocol);
        fail_with(template, records_code_validation_failed, function_boundary(protocol));
    }
}

static void close_call(Template *template) {
    RecordsProgramWriter *program = &template->protocol->program;
    const TemplateFrame *frame = top(template);
    template->depth--;
    template->state = state_after;
    if (template->text[frame->name] != '@') {
        records_program_emit(program, records_op_object, frame->count, 0);
        emit_slice(template, records_op_call, frame->name, frame->name_length);
        resolve_nested(template, frame);
        return;
    }
    if (frame->count == 0) {
        records_program_number(program, 0.0);
    }
    if (frame->count > 1) {
        fail_with(template, records_code_validation_failed, "@index only takes an offset");
    }
    records_program_emit(program, records_op_index, 0, 0);
}

static void argument_key(Template *template, uint32_t start, uint32_t length) {
    const TemplateFrame *frame = top(template);
    ProtocolText name = {template->text + start, length};
    if (template->text[frame->name] != '@') {
        emit_slice(template, records_op_string, start, length);
    } else if (!text_is(&name, "offset")) {
        fail_with(template, records_code_validation_failed, "@index only takes an offset");
    }
    template->state = state_value;
}

static void argument_colon(Template *template, uint32_t start, uint32_t length) {
    skip_space(template);
    if (peek(template, 0) != ':') {
        fail(template, "Expected ':' after argument name");
        return;
    }
    template->place++;
    argument_key(template, start, length);
}

static void nameless_argument(Template *template) {
    uint8_t byte = peek(template, 0);
    if (byte == ':') {
        fail(template, "Expected argument name before ':'");
    } else if (template->place >= template->length) {
        fail(template, "Unclosed interpolation: missing '}'");
    } else if (byte == '}') {
        fail(template, "Expected ')' after function arguments");
    } else {
        fail(template, "Expected ':' after argument name");
    }
}

static void step_argument(Template *template) {
    skip_space(template);
    if (peek(template, 0) == ')') {
        template->place++;
        close_call(template);
        return;
    }
    uint32_t start = template->place;
    uint32_t size = identifier_size(template, start, xid_start);
    if (size == 0) {
        nameless_argument(template);
        return;
    }
    for (; size > 0; size = identifier_size(template, template->place, xid_continue)) {
        template->place += size;
    }
    argument_colon(template, start, template->place - start);
}

static void expression(Template *template) {
    template->place += pair_bytes;
    template->depth = 0;
    template->state = state_value;
    push(template, frame_group, 0, 0);
    while (template->depth > 0 && template->code == 0) {
        if (template->state == state_value) {
            step_value(template);
        } else if (template->state == state_after) {
            step_after(template);
        } else {
            step_argument(template);
        }
    }
}

static void text_run(Template *template) {
    uint32_t start = template->place;
    while (template->place < template->length && !starts(template, "${") && !starts(template, "\\${")) {
        template->place++;
    }
    emit_slice(template, records_op_string, start, template->place - start);
    template->parts++;
}

static void template_part(Template *template) {
    if (starts(template, "\\${")) {
        emit_slice(template, records_op_string, template->place + 1, pair_bytes);
        template->place += escaped_opener_bytes;
        template->parts++;
    } else if (starts(template, "${")) {
        expression(template);
    } else {
        text_run(template);
    }
}

bool template_wanted(const ProtocolText *text) {
    for (uint32_t i = 0; i + 1 < text->length; i++) {
        if (text->bytes[i] == '$' && text->bytes[i + 1] == '{') {
            return true;
        }
    }
    return false;
}

uint32_t template_compile(Protocol *protocol, const RecordsOp *string, uint32_t catalog) {
    RecordsProgramWriter *program = &protocol->program;
    Template template = {protocol, program->pool + string->offset, string->offset, string->length, 0, catalog, 0, 0, state_value, 0,
                         template_frames};
    uint32_t first = program->op_count;
    while (template.place < template.length && template.code == 0) {
        template_part(&template);
    }
    if (template.parts == 0) {
        emit_slice(&template, records_op_string, 0, 0);
    }
    bool plain = template.parts == 1 && program->op_count == first + 1 && program->ops[first].code == records_op_string;
    if (!plain && template.parts > 0) {
        records_program_emit(program, records_op_concat, template.parts, 0);
    }
    return template.code;
}
