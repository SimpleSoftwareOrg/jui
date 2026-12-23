#include <string.h>

#include "route.h"

enum {
    case_bit = 0x20,
    ascii_end = 0x80,
    continuation_mask = 0xC0,
    continuation_mark = 0x80,
    continuation_bits = 6,
    continuation_value = 0x3F,
    lead_two = 0xC2,
    lead_three = 0xE0,
    lead_four = 0xF0,
    lead_end = 0xF5,
    lead_two_value = 0x1F,
    lead_three_value = 0x0F,
    lead_four_value = 0x07,
    least_three = 0x800,
    least_four = 0x10000,
    surrogate_first = 0xD800,
    surrogate_last = 0xDFFF,
    point_last = 0x10FFFF
};

typedef struct {
    uint32_t first;
    uint32_t last;
} PointRange;

typedef struct {
    uint32_t point;
    uint32_t length;
} Decoded;

static const PointRange refused_points[] = {
    {0x0000, 0x0020},   {0x005C, 0x005C},   {0x007F, 0x00A0},   {0x00AD, 0x00AD},   {0x0600, 0x0605},   {0x061C, 0x061C},
    {0x06DD, 0x06DD},   {0x070F, 0x070F},   {0x0890, 0x0891},   {0x08E2, 0x08E2},   {0x1680, 0x1680},   {0x180E, 0x180E},
    {0x2000, 0x200F},   {0x2028, 0x202F},   {0x205F, 0x2064},   {0x2066, 0x206F},   {0x3000, 0x3000},   {0xFEFF, 0xFEFF},
    {0xFFF9, 0xFFFB},   {0x110BD, 0x110BD}, {0x110CD, 0x110CD}, {0x13430, 0x1343F}, {0x1BCA0, 0x1BCA3}, {0x1D173, 0x1D17A},
    {0xE0001, 0xE007F},
};

static const uint8_t https_prefix[] = "https://";

enum { https_prefix_bytes = sizeof https_prefix - 1 };

static uint32_t sequence_length(uint8_t lead) {
    if (lead < ascii_end) {
        return 1;
    }
    if (lead < lead_two || lead >= lead_end) {
        return 0;
    }
    if (lead < lead_three) {
        return 2;
    }
    return lead < lead_four ? 3 : 4;
}

static bool point_fits(uint32_t point, uint32_t length) {
    bool surrogate = point >= surrogate_first && point <= surrogate_last;
    bool overlong = (length == 3 && point < least_three) || (length == 4 && point < least_four);
    return !surrogate && !overlong && point <= point_last;
}

static Decoded decoded_at(JuiBytes text, uint32_t spot) {
    static const uint8_t lead_values[] = {0, ascii_end - 1, lead_two_value, lead_three_value, lead_four_value};
    Decoded found = {0, sequence_length(text.bytes[spot])};
    if (found.length == 0 || found.length > text.length - spot) {
        return (Decoded){0, 0};
    }
    found.point = text.bytes[spot] & lead_values[found.length];
    for (uint32_t i = 1; i < found.length; i++) {
        uint8_t next = text.bytes[spot + i];
        if ((next & continuation_mask) != continuation_mark) {
            return (Decoded){0, 0};
        }
        found.point = found.point << continuation_bits | (next & continuation_value);
    }
    return point_fits(found.point, found.length) ? found : (Decoded){0, 0};
}

static bool refused_point(uint32_t point) {
    bool found = false;
    for (uint32_t i = 0; i < sizeof refused_points / sizeof refused_points[0]; i++) {
        found = found || (point >= refused_points[i].first && point <= refused_points[i].last);
    }
    return found;
}

static bool clean_text(JuiBytes text) {
    for (uint32_t spot = 0; spot < text.length;) {
        Decoded next = decoded_at(text, spot);
        if (next.length == 0 || refused_point(next.point)) {
            return false;
        }
        spot += next.length;
    }
    return true;
}

static bool https_start(JuiBytes url) {
    bool same = url.length > https_prefix_bytes;
    for (uint32_t i = 0; same && i < https_prefix_bytes; i++) {
        same = (url.bytes[i] | case_bit) == https_prefix[i];
    }
    return same;
}

static bool authority_ends(uint8_t byte) {
    return byte == '/' || byte == '?' || byte == '#';
}

static bool host_allowed(JuiBytes url) {
    uint32_t spot = https_prefix_bytes;
    if (url.bytes[spot] == ':') {
        return false;
    }
    while (spot < url.length && !authority_ends(url.bytes[spot])) {
        if (url.bytes[spot] == '@' || url.bytes[spot] >= ascii_end) {
            return false;
        }
        spot++;
    }
    return spot > https_prefix_bytes;
}

bool eval_url_openable(JuiBytes url) {
    return url.length <= jui_route_open_bytes && https_start(url) && clean_text(url) && host_allowed(url);
}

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
