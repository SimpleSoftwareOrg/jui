#include <stddef.h>
#include <string.h>

#include "conformance/tests/tree/tree.h"

enum {
    exact_count = 23,
    significant_cap = 19,
    exponent_clamp = 400,
    decimal_base = 10,
    event_rounds = 8
};

static const double exact_powers[exact_count] = {1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
                                                 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};

typedef struct {
    uint64_t mantissa;
    int32_t exponent;
    uint32_t digits;
    uint32_t place;
} Decimal;

static bool is_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

static void read_digits(VText text, Decimal *decimal, bool fraction) {
    while (decimal->place < text.length && is_digit(text.bytes[decimal->place])) {
        uint32_t digit = text.bytes[decimal->place] - (uint32_t)'0';
        if (decimal->digits < significant_cap) {
            decimal->mantissa = decimal->mantissa * decimal_base + digit;
            decimal->digits += decimal->mantissa != 0 ? 1 : 0;
            decimal->exponent -= fraction ? 1 : 0;
        } else if (!fraction) {
            decimal->exponent++;
        }
        decimal->place++;
    }
}

static int32_t read_exponent(VText text, uint32_t place) {
    uint32_t cursor = place;
    bool negative = cursor < text.length && text.bytes[cursor] == '-';
    cursor += cursor < text.length && (text.bytes[cursor] == '-' || text.bytes[cursor] == '+') ? 1 : 0;
    int32_t value = 0;
    while (cursor < text.length && is_digit(text.bytes[cursor])) {
        value = value < exponent_clamp ? value * decimal_base + text.bytes[cursor] - '0' : value;
        cursor++;
    }
    return negative ? -value : value;
}

static double scale(double value, int32_t exponent) {
    double result = value;
    int32_t rest = exponent < 0 ? -exponent : exponent;
    while (rest > 0) {
        int32_t step = rest < exact_count - 1 ? rest : exact_count - 1;
        result = exponent < 0 ? result / exact_powers[step] : result * exact_powers[step];
        rest -= step;
    }
    return result;
}

double vtree_parse_number(VText text) {
    Decimal decimal = {0, 0, 0, 0};
    bool negative = text.length > 0 && text.bytes[0] == '-';
    decimal.place = negative ? 1 : 0;
    read_digits(text, &decimal, false);
    if (decimal.place < text.length && text.bytes[decimal.place] == '.') {
        decimal.place++;
        read_digits(text, &decimal, true);
    }
    if (decimal.place < text.length && (text.bytes[decimal.place] == 'e' || text.bytes[decimal.place] == 'E')) {
        decimal.exponent += read_exponent(text, decimal.place + 1);
    }
    double value = scale((double)decimal.mantissa, decimal.exponent);
    return negative ? -value : value;
}

static uint32_t scalar_node(VTree *tree, const JsonEvent *event) {
    VText text = {event->text, event->length};
    switch (event->kind) {
    case json_event_string:
        return vtree_add_text(tree, vtree_string, text);
    case json_event_number:
        return vtree_add_number(tree, vtree_parse_number(text));
    case json_event_true:
        return vtree_add(tree, vtree_true);
    case json_event_false:
        return vtree_add(tree, vtree_false);
    case json_event_object_begin:
        return vtree_add(tree, vtree_object);
    case json_event_array_begin:
        return vtree_add(tree, vtree_array);
    default:
        return vtree_add(tree, vtree_null);
    }
}

static void place_node(VTree *tree, uint32_t node) {
    uint32_t parent = tree->cursor;
    if (parent == 0) {
        tree->root = tree->root == 0 ? node : tree->root;
        return;
    }
    if (tree->kind[parent] == vtree_object) {
        tree->key_start[node] = tree->key_start_pending;
        tree->key_length[node] = tree->key_length_pending;
    }
    vtree_append(tree, parent, node);
}

static void key_event(VTree *tree, const JsonEvent *event) {
    VText text = {event->text, event->length};
    uint32_t node = vtree_add_text(tree, vtree_null, text);
    if (node != 0) {
        tree->key_start_pending = tree->text_start[node];
        tree->key_length_pending = tree->text_length[node];
        vtree_release(tree, node);
    }
}

static void value_event(VTree *tree, const JsonEvent *event) {
    uint32_t node = scalar_node(tree, event);
    if (node == 0) {
        return;
    }
    place_node(tree, node);
    if (event->kind == json_event_object_begin || event->kind == json_event_array_begin) {
        tree->cursor = node;
    }
}

static bool take_value(VTree *tree, const JsonEvent *event) {
    if (event->kind == json_event_key) {
        key_event(tree, event);
    } else if (event->kind == json_event_object_end || event->kind == json_event_array_end) {
        tree->cursor = tree->parent[tree->cursor];
    } else if (event->kind != json_event_none && event->kind != json_event_start) {
        value_event(tree, event);
    }
    return true;
}

static bool take_event(VTree *tree, const JsonEvent *event) {
    if (event->kind == json_event_error) {
        tree->broken = true;
        return false;
    }
    return event->kind != json_event_end && take_value(tree, event);
}

static bool feed(VTree *tree, const uint8_t *bytes, uint32_t length) {
    uint32_t used = 0;
    bool going = true;
    while (going && used < length) {
        JsonEvent event;
        used += json_next(&tree->tokenizer, bytes + used, length - used, &event);
        going = take_event(tree, &event);
    }
    return going;
}

static void finish(VTree *tree, const uint8_t *bytes) {
    json_end_of_input(&tree->tokenizer);
    bool going = true;
    for (uint32_t round = 0; going && round < event_rounds; round++) {
        JsonEvent event;
        (void)json_next(&tree->tokenizer, bytes, 0, &event);
        going = take_event(tree, &event) && event.kind != json_event_none;
    }
}

uint32_t vtree_parse(VTree *tree, const uint8_t *bytes, uint32_t length) {
    json_open(&tree->tokenizer);
    tree->cursor = 0;
    tree->root = 0;
    tree->broken = false;
    if (feed(tree, bytes, length)) {
        finish(tree, bytes);
    }
    bool whole = !tree->broken && !tree->failed && tree->cursor == 0;
    if (!whole) {
        vtree_release(tree, tree->root);
    }
    return whole ? tree->root : 0;
}
