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

static const uint32_t refused_points[] = {
    0x00000020, 0x00005C00, 0x00007F21, 0x0000AD00, 0x00060005, 0x00061C00, 0x0006DD00, 0x00070F00,
    0x00089001, 0x0008E200, 0x00168000, 0x00180E00, 0x0020000F, 0x00202807, 0x00205F05, 0x00206609,
    0x00300000, 0x00FEFF00, 0x00FFF902, 0x0110BD00, 0x0110CD00, 0x0134300F, 0x01BCA003, 0x01D17307,
    0x0E00017E,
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

static bool https_start(JuiBytes url) {
    bool same = url.length > https_prefix_bytes && url.length <= jui_route_open_bytes;
    for (uint32_t i = 0; same && i < https_prefix_bytes; i++) {
        same = (url.bytes[i] | (i < https_letters ? case_bit : 0)) == https_prefix[i];
    }
    return same;
}

static bool authority_goes_on(uint32_t point) {
    return point != '/' && point != '?' && point != '#';
}

static bool host_takes(uint32_t point, uint32_t host) {
    return point != '@' && point < ascii_end && (host > 0 || point != ':');
}

bool eval_url_openable(JuiBytes url) {
    bool fits = https_start(url);
    bool host_open = true;
    uint32_t host = 0;
    for (uint32_t spot = https_prefix_bytes; fits && spot < url.length;) {
        uint32_t point = point_at(url, &spot);
        fits = !refused_point(point);
        host_open = host_open && authority_goes_on(point);
        if (host_open) {
            fits = fits && host_takes(point, host);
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
