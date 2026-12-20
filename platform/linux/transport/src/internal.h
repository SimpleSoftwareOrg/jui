#ifndef JUI_PLATFORM_LINUX_TRANSPORT_SRC_INTERNAL_H
#define JUI_PLATFORM_LINUX_TRANSPORT_SRC_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/transport/transport.h"

enum { link_stream = 0, link_action = 1, link_none = 2 };

enum {
    phase_idle = 0,
    phase_connecting = 1,
    phase_head = 2,
    phase_body = 3,
    phase_frames = 4,
    phase_lines = 5,
    phase_done = 6
};

enum { body_length = 0, body_chunked = 1, body_close = 2 };

enum { chunk_size = 0, chunk_data = 1, chunk_data_end = 2, chunk_trailer = 3 };

enum {
    opcode_continuation = 0,
    opcode_text = 1,
    opcode_binary = 2,
    opcode_close = 8,
    opcode_ping = 9,
    opcode_pong = 10
};

enum { receive_rounds = 8, sha1_digest_bytes = 20, websocket_nonce_bytes = 16, frame_header_cap = 14 };

void link_reset(TransportLink *link, uint32_t role);
uint32_t link_available(const TransportLink *link);
const uint8_t *link_cursor(const TransportLink *link);
void link_consume(TransportLink *link, uint32_t length);
bool link_append(TransportLink *link, const void *bytes, uint32_t length);
uint32_t link_out_room(TransportLink *link);

bool url_parse(TransportUrl *url, const char *text, uint32_t *error);

uint32_t socket_open(TransportLink *link, const TransportUrl *url);
uint32_t socket_finish_connect(TransportLink *link, uint32_t next_phase);
uint32_t socket_receive(TransportLink *link);
uint32_t socket_flush(TransportLink *link);
void socket_close(TransportLink *link);
bool random_fill(Transport *transport, uint8_t *out, uint32_t length);

void base64_encode(const uint8_t *bytes, uint32_t length, uint8_t *out);
void sha1_digest(const uint8_t *bytes, uint32_t length, uint8_t *digest);

bool http_get(TransportLink *link, const TransportUrl *url);
bool http_post(TransportLink *link, const TransportUrl *url, const uint8_t *body, uint32_t length);
bool http_upgrade(Transport *transport, TransportLink *link, const TransportUrl *url);
uint32_t http_head(TransportLink *link);

uint32_t body_process(Transport *transport, TransportLink *link);
uint32_t frames_process(Transport *transport, TransportLink *link);
bool frame_write(Transport *transport, uint32_t opcode, const uint8_t *payload, uint32_t length);

uint32_t feed_bytes(Transport *transport, TransportLink *link, const uint8_t *bytes, uint32_t length);
uint32_t feed_link(Transport *transport, TransportLink *link, uint64_t limit);
bool feed_newline(Transport *transport, TransportLink *link);
void feed_release(Transport *transport, const TransportLink *link);

void session_step(Transport *transport, uint64_t now);
void session_failed(Transport *transport, uint32_t error, uint64_t now);
void session_opened(Transport *transport);
void session_ended(Transport *transport);

void actions_step(Transport *transport, uint64_t now);
void actions_failed(Transport *transport);
void actions_finished(Transport *transport);

#endif
