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
    span_more = 0xFF,
    ten = 10,
    hex_prefix_bytes = 2,
    part_digits = 3,
    part_most = 255,
    address_parts = 4,
    port_digits = 5,
    port_most = 65535,
    label_most = 63,
    host_most = 253
};

static const uint32_t refused_points[] = {
    0x00000020, 0x00005C00, 0x00007F21, 0x0000AD00, 0x00060005, 0x00061C00, 0x0006DD00, 0x00070F00,
    0x00089001, 0x0008E200, 0x00168000, 0x00180E00, 0x0020000F, 0x00202807, 0x00205F05, 0x00206609,
    0x00300000, 0x00FEFF00, 0x00FFF902, 0x0110BD00, 0x0110CD00, 0x0134300F, 0x01BCA003, 0x01D17307,
    0x0E00017E,
};

static const char scheme_ends[] = "://";

enum { https_letters = 5, https_prefix_bytes = https_letters + sizeof scheme_ends - 1 };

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
    for (uint32_t i = 0; i < sizeof refused_points / sizeof refused_points[0]; i++) {
        if (point - (refused_points[i] >> span_bits) <= (refused_points[i] & span_more)) {
            return true;
        }
    }
    return false;
}

static bool https_start(JuiBytes url) {
    bool fits = url.length > https_prefix_bytes && url.length <= jui_route_open_bytes;
    JuiBytes scheme = {url.bytes, https_letters};
    return fits && eval_same_folded(scheme, "https") && memcmp(url.bytes + https_letters, scheme_ends, sizeof scheme_ends - 1) == 0;
}

static bool clean_text(JuiBytes url) {
    bool clean = true;
    for (uint32_t spot = 0; clean && spot < url.length;) {
        clean = !refused_point(point_at(url, &spot));
    }
    return clean;
}

static bool decimal_up_to(JuiBytes text, uint32_t digits, uint32_t most) {
    bool fits = text.length > 0 && text.length <= digits;
    uint32_t value = 0;
    for (uint32_t i = 0; fits && i < text.length; i++) {
        fits = text.bytes[i] >= '0' && text.bytes[i] <= '9';
        value = value * ten + text.bytes[i] - '0';
    }
    return fits && value <= most;
}

static bool address_part(JuiBytes label) {
    return decimal_up_to(label, part_digits, part_most) && (label.length == 1 || label.bytes[0] != '0');
}

static bool reads_as_number(JuiBytes label) {
    bool hex = label.length >= hex_prefix_bytes && label.bytes[0] == '0' && (label.bytes[1] | case_bit) == 'x';
    bool number = true;
    for (uint32_t i = hex ? hex_prefix_bytes : 0; number && i < label.length; i++) {
        uint8_t byte = label.bytes[i];
        number = (byte >= '0' && byte <= '9') || (hex && (byte | case_bit) >= 'a' && (byte | case_bit) <= 'f');
    }
    return number;
}

static bool label_allowed(JuiBytes label) {
    bool fits = label.length > 0 && label.length <= label_most && label.bytes[0] != '-' && label.bytes[label.length - 1] != '-';
    for (uint32_t i = 0; fits && i < label.length; i++) {
        fits = eval_alphanumeric(label.bytes[i]) || label.bytes[i] == '-';
    }
    return fits;
}

static bool host_allowed(JuiBytes host) {
    bool fits = host.length <= host_most;
    bool address = true;
    uint32_t parts = 0;
    uint32_t start = 0;
    JuiBytes label = {host.bytes, 0};
    for (uint32_t i = 0; fits && i <= host.length; i++) {
        if (i == host.length || host.bytes[i] == '.') {
            label = (JuiBytes){host.bytes + start, i - start};
            fits = label_allowed(label);
            address = address && address_part(label);
            parts++;
            start = i + 1;
        }
    }
    return fits && (!reads_as_number(label) || (address && parts == address_parts));
}

static bool authority_goes_on(uint8_t byte) {
    return byte != '/' && byte != '?' && byte != '#';
}

static bool authority_allowed(JuiBytes url) {
    uint32_t end = https_prefix_bytes;
    while (end < url.length && authority_goes_on(url.bytes[end])) {
        end++;
    }
    uint32_t colon = https_prefix_bytes;
    while (colon < end && url.bytes[colon] != ':') {
        colon++;
    }
    JuiBytes host = {url.bytes + https_prefix_bytes, colon - https_prefix_bytes};
    if (!host_allowed(host)) {
        return false;
    }
    return colon == end || decimal_up_to((JuiBytes){url.bytes + colon + 1, end - colon - 1}, port_digits, port_most);
}

__attribute__((minsize)) bool eval_url_openable_raw(const uint8_t *bytes, uint32_t length) {
    JuiBytes url = {bytes, length};
    return https_start(url) && clean_text(url) && authority_allowed(url);
}

void route_open_ready_raw(JuiRouting *routing, const uint8_t *bytes, uint32_t length) {
    if (!routing->collect_open) {
        return;
    }
    routing->open.state = jui_open_ready;
    routing->open.url_length = length;
    memcpy(routing->open.url, bytes, length);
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
