#include <string.h>

#include "platform/linux/transport/src/internal.h"
#include "rt/conv.h"

enum {
    fin_bit = 128,
    reserved_bits = 112,
    opcode_bits = 15,
    mask_bit = 128,
    length_bits = 127,
    length_short = 126,
    length_long = 127,
    short_bytes = 2,
    long_bytes = 8,
    small_header = 2,
    mask_bytes = 4,
    control_cap = 125,
    short_cap = 65535,
    close_normal = 1000,
    close_code_bytes = 2,
    byte_bits = 8
};

enum { frame_header = 0, frame_payload = 1 };

typedef struct {
    uint32_t opcode;
    uint32_t size;
    uint32_t control;
    uint64_t length;
    bool final;
} FrameHeader;

static uint64_t read_big(const uint8_t *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t i = 0; i < count; i++) {
        value = (value << byte_bits) | bytes[i];
    }
    return value;
}

static uint32_t read_header(const TransportLink *link, FrameHeader *header, bool *complete) {
    const uint8_t *bytes = link_cursor(link);
    uint32_t available = link_available(link);
    *complete = false;
    if (available < small_header) {
        return transport_error_none;
    }
    if ((bytes[0] & reserved_bits) != 0 || (bytes[1] & mask_bit) != 0) {
        return transport_error_frame;
    }
    uint32_t short_length = bytes[1] & length_bits;
    uint32_t extra = short_length == length_short ? short_bytes : short_length == length_long ? long_bytes : 0;
    if (available < small_header + extra) {
        return transport_error_none;
    }
    header->opcode = bytes[0] & opcode_bits;
    header->final = (bytes[0] & fin_bit) != 0;
    header->size = small_header + extra;
    header->length = extra == 0 ? short_length : read_big(bytes + small_header, extra);
    *complete = true;
    return transport_error_none;
}

static uint32_t data_frame(TransportLink *link, const FrameHeader *header, bool *progress) {
    bool continuation = header->opcode == opcode_continuation;
    if ((header->opcode != opcode_text && !continuation) || continuation != link->message_open) {
        return transport_error_frame;
    }
    link->message_bytes = (continuation ? link->message_bytes : 0) + header->length;
    if (header->length > transport_message_cap || link->message_bytes > transport_message_cap) {
        return transport_error_frame;
    }
    link->message_open = true;
    link->final = header->final;
    link->left = header->length;
    link->chunk = frame_payload;
    link_consume(link, header->size);
    *progress = true;
    return transport_error_none;
}

static uint32_t close_frame(Transport *transport, TransportLink *link, const uint8_t *payload, uint32_t length) {
    uint64_t code = length >= close_code_bytes ? read_big(payload, close_code_bytes) : close_normal;
    if (!frame_write(transport, opcode_close, payload, length >= close_code_bytes ? close_code_bytes : 0)) {
        return transport_error_closed;
    }
    if (code != close_normal) {
        return transport_error_closed;
    }
    link->phase = phase_done;
    return transport_error_none;
}

static uint32_t control_answer(Transport *transport, TransportLink *link, const FrameHeader *header) {
    const uint8_t *payload = link_cursor(link) + header->size;
    if (header->opcode == opcode_close) {
        return close_frame(transport, link, payload, header->control);
    }
    return header->opcode == opcode_ping || header->opcode == opcode_pong ? transport_error_none : transport_error_frame;
}

static uint32_t control_frame(Transport *transport, TransportLink *link, FrameHeader *header, bool *progress) {
    if (!header->final || header->length > control_cap || conv_u64_to_u32(header->length, &header->control) != CONV_OK) {
        return transport_error_frame;
    }
    if (link_available(link) < header->size + header->control) {
        return transport_error_none;
    }
    const uint8_t *payload = link_cursor(link) + header->size;
    if (header->opcode == opcode_ping && !frame_write(transport, opcode_pong, payload, header->control)) {
        return transport_error_none;
    }
    uint32_t error = control_answer(transport, link, header);
    link_consume(link, header->size + header->control);
    *progress = true;
    return error;
}

static uint32_t frame_begin(Transport *transport, TransportLink *link, bool *progress) {
    FrameHeader header;
    memset(&header, 0, sizeof header);
    bool complete = false;
    uint32_t error = read_header(link, &header, &complete);
    if (error != transport_error_none || !complete) {
        return error;
    }
    if (header.opcode >= opcode_close) {
        return control_frame(transport, link, &header, progress);
    }
    return data_frame(link, &header, progress);
}

static uint32_t frame_rest(Transport *transport, TransportLink *link, bool *progress) {
    uint32_t fed = feed_link(transport, link, link->left);
    link->left -= fed;
    *progress = fed > 0;
    if (link->left > 0) {
        return transport_error_none;
    }
    link->chunk = frame_header;
    if (link->final) {
        link->message_open = false;
        link->newline_pending = true;
    }
    *progress = true;
    return transport_error_none;
}

static uint32_t frames_step(Transport *transport, TransportLink *link, bool *progress) {
    if (link->newline_pending) {
        *progress = feed_newline(transport, link);
        return transport_error_none;
    }
    if (link->chunk == frame_payload) {
        return frame_rest(transport, link, progress);
    }
    return frame_begin(transport, link, progress);
}

uint32_t frames_process(Transport *transport, TransportLink *link) {
    uint32_t error = transport_error_none;
    bool progress = true;
    while (error == transport_error_none && progress && link->phase == phase_frames) {
        progress = false;
        error = frames_step(transport, link, &progress);
    }
    return error;
}

static uint32_t frame_head(uint8_t *head, uint32_t opcode, uint32_t length) {
    uint32_t extra = length > short_cap ? long_bytes : length > control_cap ? short_bytes : 0;
    uint32_t marker = extra == long_bytes ? length_long : extra == short_bytes ? length_short : length;
    head[0] = (fin_bit | opcode) & UINT8_MAX;
    head[1] = (mask_bit | marker) & UINT8_MAX;
    uint64_t wide = length;
    for (uint32_t i = 0; i < extra; i++) {
        head[small_header + i] = (wide >> ((extra - 1 - i) * byte_bits)) & UINT8_MAX;
    }
    return small_header + extra;
}

bool frame_write(Transport *transport, uint32_t opcode, const uint8_t *payload, uint32_t length) {
    TransportLink *link = &transport->stream;
    uint8_t head[frame_header_cap];
    uint32_t size = frame_head(head, opcode, length);
    if (link_out_room(link) < size + mask_bytes + length || !random_fill(transport, head + size, mask_bytes)) {
        return false;
    }
    const uint8_t *mask = head + size;
    if (!link_append(link, head, size + mask_bytes)) {
        return false;
    }
    uint8_t *out = link->out + link->out_used;
    for (uint32_t i = 0; i < length; i++) {
        out[i] = payload[i] ^ mask[i % mask_bytes];
    }
    link->out_used += length;
    return true;
}
