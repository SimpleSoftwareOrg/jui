#include "pass.h"

#include <string.h>

enum {
    short_steps = 4,
    short_step_digits = 3,
    short_tenth_bytes = 2
};

typedef struct {
    JuiBytes whole;
    uint32_t dropped;
    uint8_t tenth;
    bool minus;
    bool percent;
    bool valid;
} Short;

static uint8_t byte_at(JuiBytes text, uint32_t offset) {
    return offset < text.length ? text.bytes[offset] : 0;
}

static bool digit_at(JuiBytes text, uint32_t offset) {
    uint8_t byte = byte_at(text, offset);
    return byte >= '0' && byte <= '9';
}

static uint32_t digits_from(JuiBytes text, uint32_t offset) {
    uint32_t count = 0;
    while (digit_at(text, offset + count)) {
        count++;
    }
    return count;
}

static uint32_t dropped_by(uint8_t mark) {
    static const uint8_t marks[short_steps] = {'k', 'M', 'G', 'T'};
    for (uint32_t step = 0; step < short_steps; step++) {
        if (marks[step] == mark) {
            return (step + 1) * short_step_digits;
        }
    }
    return 0;
}

static Short short_form(JuiBytes words) {
    Short form = {{words.bytes, 0}, 0, 0, byte_at(words, 0) == '-', false, false};
    uint32_t offset = form.minus ? 1 : 0;
    form.whole = (JuiBytes){words.bytes + offset, digits_from(words, offset)};
    offset += form.whole.length;
    if (byte_at(words, offset) == '.' && digits_from(words, offset + 1) == 1) {
        form.tenth = words.bytes[offset + 1];
        offset += short_tenth_bytes;
    }
    form.dropped = dropped_by(byte_at(words, offset));
    offset += form.dropped > 0 ? 1 : 0;
    form.percent = byte_at(words, offset) == '%';
    offset += form.percent ? 1 : 0;
    form.valid = offset == words.length && form.whole.length > 0 && (form.dropped > 0 || (form.percent && form.tenth == 0));
    return form;
}

static uint32_t number_end(JuiBytes told, uint32_t offset) {
    uint32_t end = offset + digits_from(told, offset);
    uint32_t decimals = byte_at(told, end) == '.' ? digits_from(told, end + 1) : 0;
    return decimals > 0 ? end + 1 + decimals : end;
}

static bool number_starts(JuiBytes told, uint32_t offset) {
    return digit_at(told, offset) && (offset == 0 || (!digit_at(told, offset - 1) && told.bytes[offset - 1] != '.'));
}

static bool shortens(const Short *form, JuiBytes told, uint32_t offset) {
    if (!number_starts(told, offset) || digits_from(told, offset) != form->whole.length + form->dropped) {
        return false;
    }
    bool signs = !form->minus || (offset > 0 && told.bytes[offset - 1] == '-');
    bool tenths = form->tenth == 0 || told.bytes[offset + form->whole.length] == form->tenth;
    bool percents = form->percent == (byte_at(told, number_end(told, offset)) == '%');
    return signs && tenths && percents && memcmp(told.bytes + offset, form->whole.bytes, form->whole.length) == 0;
}

bool pass_shortens(JuiBytes told, JuiBytes words) {
    Short form = short_form(words);
    for (uint32_t offset = 0; form.valid && offset < told.length; offset++) {
        if (shortens(&form, told, offset)) {
            return true;
        }
    }
    return false;
}
