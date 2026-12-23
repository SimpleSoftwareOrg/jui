#include <string.h>

#include "route.h"

enum {
    case_bit = 0x20,
    ascii_end = 0x80,
    continuation_bits = 6,
    continuation_value = 0x3F,
    lead_two = 0xC2,
    lead_three = 0xE0,
    lead_four = 0xF0,
    lead_end = 0xF5,
    lead_value = 0x3F,
    surrogate_first = 0xD800,
    surrogate_points = 0x800,
    point_last = 0x10FFFF,
    span_bits = 8,
    span_more = 0xFF
};

#define SPAN(first, last) (((uint32_t)(first) << span_bits) | ((last) - (first)))

static const uint32_t refused_points[] = {
    SPAN(0x0000, 0x0020),   SPAN(0x005C, 0x005C),   SPAN(0x007F, 0x00A0),   SPAN(0x00AD, 0x00AD),   SPAN(0x0600, 0x0605),
    SPAN(0x061C, 0x061C),   SPAN(0x06DD, 0x06DD),   SPAN(0x070F, 0x070F),   SPAN(0x0890, 0x0891),   SPAN(0x08E2, 0x08E2),
    SPAN(0x1680, 0x1680),   SPAN(0x180E, 0x180E),   SPAN(0x2000, 0x200F),   SPAN(0x2028, 0x202F),   SPAN(0x205F, 0x2064),
    SPAN(0x2066, 0x206F),   SPAN(0x3000, 0x3000),   SPAN(0xFEFF, 0xFEFF),   SPAN(0xFFF9, 0xFFFB),   SPAN(0x110BD, 0x110BD),
    SPAN(0x110CD, 0x110CD), SPAN(0x13430, 0x1343F), SPAN(0x1BCA0, 0x1BCA3), SPAN(0x1D173, 0x1D17A), SPAN(0xE0001, 0xE007F),
};

static const uint8_t https_prefix[] = "https://";

enum { https_prefix_bytes = sizeof https_prefix - 1, https_letters = 5 };

static uint32_t point_at(JuiBytes text, uint32_t *spot) {
    static const uint32_t least[] = {0, ascii_end, surrogate_points, UINT16_MAX + 1};
    uint32_t point = text.bytes[(*spot)++];
    if (point < ascii_end) {
        return point;
    }
    uint32_t following = 1u + (point >= lead_three) + (point >= lead_four);
    if (point < lead_two || point >= lead_end || following > text.length - *spot) {
        return 0;
    }
    uint32_t floor = least[following];
    for (point &= lead_value >> following; following > 0; following--) {
        uint32_t next = text.bytes[(*spot)++] ^ ascii_end;
        if (next > continuation_value) {
            return 0;
        }
        point = point << continuation_bits | next;
    }
    return point < floor || point - surrogate_first < surrogate_points || point > point_last ? 0 : point;
}

static bool refused_point(uint32_t point) {
    bool found = false;
    for (uint32_t i = 0; i < sizeof refused_points / sizeof refused_points[0]; i++) {
        found = found || point - (refused_points[i] >> span_bits) <= (refused_points[i] & span_more);
    }
    return found;
}

bool eval_url_openable(JuiBytes url) {
    bool fits = url.length > https_prefix_bytes && url.length <= jui_route_open_bytes;
    for (uint32_t i = 0; fits && i < https_prefix_bytes; i++) {
        fits = (url.bytes[i] | (i < https_letters ? case_bit : 0)) == https_prefix[i];
    }
    bool host_open = true;
    uint32_t host = 0;
    for (uint32_t spot = https_prefix_bytes; fits && spot < url.length;) {
        uint32_t point = point_at(url, &spot);
        fits = !refused_point(point);
        host_open = host_open && point != '/' && point != '?' && point != '#';
        if (host_open) {
            fits = fits && point != '@' && point < ascii_end && (host > 0 || point != ':');
            host++;
        }
    }
    return fits && host > 0;
}

void route_open_ready(JuiRouting *routing, JuiBytes url) {
    if (!routing->collect_open) {
        return;
    }
    routing->open.state = jui_open_ready;
    routing->open.url_length = url.length;
    memcpy(routing->open.url, url.bytes, url.length);
}

uint32_t jui_eval_route_open_state(const JuiRouting *routing) {
    return routing->open.state;
}

bool jui_eval_route_take_open(JuiRouting *routing, JuiBytes *url) {
    bool ready = routing->open.state == jui_open_ready;
    url->bytes = routing->open.url;
    url->length = routing->open.url_length;
    routing->open.state = jui_open_none;
    return ready;
}
