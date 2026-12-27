#include "parts.h"

enum {
    text_navigate,
    text_back,
    text_route_path,
    text_stack_path,
    text_replace,
    text_route
};

enum {
    hash_mask = 2097151,
    depth_shift = 21,
    depth_mask = 255,
    seen_bit = 536870912,
    host_bit = 1073741824
};

const char *const nav_texts[nav_text_total] = {"navigate", "back", "/nav/route", "/nav/stack", "replace", "route",
                                               "needs you", "trouble"};

static uint32_t navigate(SdkNode node) {
    uint32_t route = sdk_model(text_route_path);
    if (sdk_number(node, sdk_argument(text_replace)) == 0) {
        sdk_list_push(node, sdk_model(text_stack_path), route);
    }
    sdk_write_text(node, route, sdk_argument(text_route));
    return 1;
}

static uint32_t back(SdkNode node) {
    return sdk_list_pop(node, sdk_model(text_stack_path), sdk_model(text_route_path));
}

static uint32_t route_word(SdkNode node) {
    uint32_t depth = nav_less(sdk_list_count(node, sdk_model(text_stack_path)), depth_mask);
    return (sdk_text_hash(node, nav_nav_host_route) & hash_mask) | depth << depth_shift | seen_bit;
}

static uint32_t depth_of(uint32_t word) {
    return word >> depth_shift & depth_mask;
}

void nav_host_history(SdkNode node) {
    uint32_t last = sdk_state(node);
    uint32_t now = route_word(node);
    if ((last & ~(uint32_t)host_bit) == now) {
        return;
    }
    if ((last & host_bit) == 0 && sdk_text_length(node, nav_nav_host_route) > 0) {
        bool deeper = last != 0 && depth_of(now) > depth_of(last);
        sdk_route_changed(node, nav_nav_host_route, deeper ? sdk_route_push : sdk_route_replace);
    }
    sdk_set_state(node, now);
}

static uint32_t returned(SdkNode node) {
    sdk_set_state(node, host_bit);
    (void)sdk_list_pop(node, sdk_model(text_stack_path), sdk_model(text_route_path));
    sdk_write_text(node, nav_nav_host_route, sdk_ref_scratch);
    return 1;
}

uint32_t nav_host_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_route) {
        return returned(node);
    }
    if (kind != sdk_event_key || argument != sdk_key_escape) {
        return 0;
    }
    return back(node);
}

const SdkFunction nav_calls[nav_call_total] = {{text_navigate, navigate}, {text_back, back}};

void nav_put_text(const char *word) {
    for (uint32_t i = 0; word[i] != 0; i++) {
        (void)sdk_scratch_put((uint8_t)word[i]);
    }
}

uint32_t nav_put_slot(SdkNode node, uint32_t slot, uint32_t points) {
    uint32_t length = 0;
    uint32_t seen = 0;
    sdk_scratch_clear();
    for (;;) {
        uint32_t byte = sdk_text_byte(node, slot, length);
        bool head = (byte & nav_utf8_tail_mask) != nav_utf8_tail;
        seen += head ? 1 : 0;
        bool capped = points != 0 && (seen >= points || (length >= nav_note_safe_bytes && head));
        if (byte == sdk_byte_end || capped) {
            return length;
        }
        length++;
        (void)sdk_scratch_put(byte);
    }
}

static bool own_route(SdkNode bar) {
    uint32_t kind = sdk_kind(bar);
    return kind >= nav_nav_bar && kind <= nav_drawer && sdk_writes(bar, nav_nav_bar_route) != 0;
}

void nav_go(SdkNode item) {
    uint32_t home = sdk_model(text_route_path);
    uint32_t stack = sdk_model(text_stack_path);
    SdkNode bar = sdk_parent(item);
    bool own = own_route(bar);
    SdkNode owner = own ? bar : item;
    uint32_t target = own ? nav_nav_bar_route : home;
    if (nav_put_slot(item, nav_nav_item_route, 0) == 0 || sdk_text_hash(owner, target) == sdk_text_hash(item, sdk_ref_scratch)) {
        return;
    }
    uint32_t last = sdk_text_hash(item, home);
    uint32_t kept = sdk_text_length(item, home);
    if (kept != 0) {
        sdk_list_push(item, stack, home);
    }
    sdk_write_text(owner, target, sdk_ref_scratch);
    if (kept != 0 && sdk_text_hash(item, home) == last) {
        (void)sdk_list_pop(item, stack, home);
    }
}
