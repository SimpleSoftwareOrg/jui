#ifndef JUI_PROTOCOL_TEMPLATE_H
#define JUI_PROTOCOL_TEMPLATE_H

#include "protocol/src/internal.h"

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

__attribute__((warn_unused_result)) static inline uint8_t template_peek(const Template *template, uint32_t ahead) {
    return template->place + ahead < template->length ? template->text[template->place + ahead] : 0;
}

void template_space(Template *template);
void template_fail(Template *template, const char *message);
void template_slice(Template *template, uint32_t code, uint32_t start, uint32_t length);
__attribute__((warn_unused_result)) bool template_starts(const Template *template, const char *text);
__attribute__((warn_unused_result)) uint32_t template_identifier_size(const Template *template, uint32_t place, uint32_t wanted);

#endif
