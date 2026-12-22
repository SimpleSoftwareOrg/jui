#include <string.h>

#include "route.h"

static const uint8_t open_long_text[] = "The URL is too long";

static uint32_t copy_bytes(uint8_t *target, JuiBytes source, uint32_t capacity) {
    uint32_t length = source.length < capacity ? source.length : capacity;
    if (length > 0) {
        memcpy(target, source.bytes, length);
    }
    return length;
}

static JuiBytes open_words(const uint8_t *bytes, uint32_t length) {
    JuiBytes words = {bytes, length};
    return words;
}

void route_open_ready(JuiRouting *routing, uint32_t surface, JuiBytes url) {
    if (!routing->collect_open) {
        return;
    }
    if (url.length > jui_route_open_bytes) {
        route_open_refused(routing, surface, open_words(open_long_text, sizeof open_long_text - 1));
        return;
    }
    routing->open.state = jui_open_ready;
    routing->open.surface = surface;
    routing->open.url_length = copy_bytes(routing->open.url, url, jui_route_open_bytes);
    routing->open.message_length = 0;
}

void route_open_refused(JuiRouting *routing, uint32_t surface, JuiBytes message) {
    if (!routing->collect_open) {
        return;
    }
    routing->open.state = jui_open_refused;
    routing->open.surface = surface < records_cap_surface ? surface : RECORDS_NONE;
    routing->open.url_length = 0;
    routing->open.message_length = copy_bytes(routing->open.message, message, jui_route_message_bytes);
}

uint32_t jui_eval_route_open_state(const JuiRouting *routing) {
    return routing->open.state;
}

bool jui_eval_route_take_open(JuiRouting *routing, JuiBytes *url) {
    if (routing->open.state != jui_open_ready) {
        return false;
    }
    url->bytes = routing->open.url;
    url->length = routing->open.url_length;
    routing->open.state = jui_open_none;
    return true;
}

bool jui_eval_route_take_refusal(JuiRouting *routing, uint32_t *surface, JuiBytes *message) {
    if (routing->open.state != jui_open_refused) {
        return false;
    }
    *surface = routing->open.surface;
    message->bytes = routing->open.message;
    message->length = routing->open.message_length;
    routing->open.state = jui_open_none;
    return true;
}
