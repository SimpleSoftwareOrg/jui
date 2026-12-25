#include "protocol/src/template.h"

#include <stddef.h>
#include <string.h>

uint8_t template_peek(const Template *template, uint32_t ahead) {
    return template->place + ahead < template->length ? template->text[template->place + ahead] : 0;
}

void template_space(Template *template) {
    uint8_t byte = template_peek(template, 0);
    while (byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r') {
        template->place++;
        byte = template_peek(template, 0);
    }
}

void template_fail(Template *template, const char *message) {
    static const uint8_t value_name[] = "value";
    ProtocolText argument = {value_name, sizeof value_name - 1};
    if (template->code == 0) {
        template->code = protocol_fail_value(template->protocol, records_code_validation_failed, message, &argument);
    }
}

void template_slice(Template *template, uint32_t code, uint32_t start, uint32_t length) {
    RecordsProgramWriter *program = &template->protocol->program;
    records_program_text(program, code, NULL, 0);
    if (!program->failed && length > 0) {
        program->ops[program->op_count - 1].offset = template->base + start;
        program->ops[program->op_count - 1].length = length;
    }
}

bool template_starts(const Template *template, const char *text) {
    uint32_t length = text_size(text);
    return template->length - template->place >= length && memcmp(template->text + template->place, text, length) == 0;
}

uint32_t template_identifier_size(const Template *template, uint32_t place, uint32_t wanted) {
    uint32_t size = 0;
    uint32_t length = place < template->length ? template->length - place : 0;
    uint32_t kind = xid_class(template->text + place, length, &size);
    return kind >= wanted && kind != xid_none ? size : 0;
}
