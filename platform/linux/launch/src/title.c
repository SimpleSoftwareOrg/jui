#include "platform/linux/launch/launch.h"

#include <string.h>

enum {
    ascii_end = 0x80,
    first_printable = 0x20,
    delete_mark = 0x7F,
    second_control_end = 0xA0,
    two_lead = 0xC0,
    three_lead = 0xE0,
    four_lead = 0xF0,
    lead_end = 0xF8,
    three_least = 0x800,
    four_least = 0x10000,
    surrogate_first = 0xD800,
    surrogate_end = 0xE000,
    code_end = 0x110000,
    tail_mask = 0xC0,
    tail_mark = 0x80,
    tail_bits = 6,
    tail_value = 0x3F,
    two_value = 0x1F,
    three_value = 0x0F,
    four_value = 0x07
};

typedef struct {
    uint32_t code;
    uint32_t tails;
    uint32_t least;
} Lead;

static Lead lead_of(uint8_t byte) {
    Lead lead = {code_end, 0, 0};
    if (byte < ascii_end) {
        lead.code = byte;
    } else if (byte >= two_lead && byte < three_lead) {
        lead = (Lead){byte & two_value, 1, ascii_end};
    } else if (byte >= three_lead && byte < four_lead) {
        lead = (Lead){byte & three_value, 2, three_least};
    } else if (byte >= four_lead && byte < lead_end) {
        lead = (Lead){byte & four_value, 3, four_least};
    }
    return lead;
}

static bool may_show(uint32_t code) {
    bool control = code < first_printable || (code >= delete_mark && code < second_control_end);
    bool surrogate = code >= surrogate_first && code < surrogate_end;
    return !control && !surrogate && code < code_end;
}

bool launch_title_fits(const char *title) {
    size_t length = title != NULL ? strlen(title) : 0;
    if (length == 0 || length > launch_title_bytes) {
        return false;
    }
    for (size_t place = 0; place < length;) {
        Lead lead = lead_of((uint8_t)title[place++]);
        uint32_t code = lead.code;
        for (uint32_t tail = 0; tail < lead.tails; tail++, place++) {
            uint8_t byte = (uint8_t)title[place];
            if ((byte & tail_mask) != tail_mark) {
                return false;
            }
            code = code << tail_bits | (byte & tail_value);
        }
        if (code < lead.least || !may_show(code)) {
            return false;
        }
    }
    return true;
}
