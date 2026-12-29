#ifndef JUI_PLATFORM_LINUX_TRANSPORT_TRANSPORT_H
#define JUI_PLATFORM_LINUX_TRANSPORT_TRANSPORT_H

#include <poll.h>
#include <stdbool.h>
#include <stdint.h>

#include "protocol/protocol.h"

enum {
    transport_in_bytes = 16384,
    transport_head_bytes = 4096,
    transport_request_bytes = 2048,
    transport_out_bytes = protocol_json_outbox_bytes + transport_request_bytes,
    transport_host_bytes = 256,
    transport_path_bytes = 1024,
    transport_unix_path_max = 107,
    transport_port_bytes = 8,
    transport_message_cap = 1048576,
    transport_key_bytes = 24,
    transport_accept_bytes = 28,
    transport_random_bytes = 64,
    transport_poll_count = 2
};

enum {
    transport_scheme_none = 0,
    transport_scheme_http = 1,
    transport_scheme_ws = 2,
    transport_scheme_unix = 3
};

enum {
    transport_state_waiting = 0,
    transport_state_connecting = 1,
    transport_state_open = 2,
    transport_state_ended = 3
};

enum {
    transport_delete_bytes = records_cap_surface * sizeof(RecordsSurfaceDelete) + sizeof(RecordsCommit)
};

enum {
    transport_delete_state_none = 0,
    transport_delete_state_closing = 1,
    transport_delete_state_held = 2
};

enum {
    transport_error_none = 0,
    transport_error_resolve = 1,
    transport_error_connect = 2,
    transport_error_socket = 3,
    transport_error_closed = 4,
    transport_error_timeout = 5,
    transport_error_status = 6,
    transport_error_head = 7,
    transport_error_body = 8,
    transport_error_handshake = 9,
    transport_error_frame = 10,
    transport_error_random = 11,
    transport_error_path = 12,
    transport_error_count = 13
};

typedef struct {
    const char *stream_url;
    const char *action_url;
    ProtocolConfig protocol;
    uint64_t retry_first_microseconds;
    uint64_t retry_cap_microseconds;
    uint64_t open_timeout_microseconds;
} TransportConfig;

typedef struct {
    uint32_t state;
    uint32_t error;
    uint32_t http_status;
    uint32_t failures;
    uint32_t sessions;
    uint32_t actions_sent;
    uint32_t actions_failed;
    uint32_t lines_dropped;
    uint64_t retry_at;
} TransportStatus;

typedef struct {
    uint32_t scheme;
    uint32_t authority_length;
    uint32_t path_length;
    uint8_t host[transport_host_bytes];
    uint8_t authority[transport_host_bytes];
    uint8_t port[transport_port_bytes];
    uint8_t path[transport_path_bytes];
} TransportUrl;

typedef struct {
    int32_t socket;
    uint32_t role;
    uint32_t phase;
    uint32_t body;
    uint32_t chunk;
    uint32_t opcode;
    uint64_t left;
    uint64_t message_bytes;
    uint64_t started_at;
    uint32_t in_start;
    uint32_t in_used;
    uint32_t out_sent;
    uint32_t out_used;
    uint32_t status;
    bool websocket;
    bool final;
    bool message_open;
    bool newline_pending;
    bool ending;
    bool stalled;
    bool eof;
    uint8_t last_byte;
    uint8_t accept[transport_accept_bytes];
    uint8_t input[transport_in_bytes];
    uint8_t out[transport_out_bytes];
} TransportLink;

typedef struct {
    uint32_t state;
    uint32_t length;
    uint8_t bytes[transport_delete_bytes];
} TransportDelete;

typedef struct {
    TransportUrl stream_url;
    TransportUrl action_url;
    TransportLink stream;
    TransportLink action;
    TransportStatus status;
    uint64_t retry_first;
    uint64_t retry_cap;
    uint64_t open_timeout;
    uint32_t owner;
    uint32_t random_used;
    bool reset_pending;
    bool act_lost;
    uint8_t random[transport_random_bytes];
    TransportDelete pending_delete;
    Protocol protocol;
} Transport;

bool transport_open(Transport *transport, const TransportConfig *config);
bool transport_number_presses(Transport *transport);
void transport_close(Transport *transport);
void transport_step(Transport *transport, uint64_t now);
uint32_t transport_descriptors(const Transport *transport, struct pollfd *descriptors, uint32_t capacity);
uint64_t transport_wake_at(const Transport *transport);
uint64_t transport_retry_delay(const Transport *transport);
const uint8_t *transport_records(const Transport *transport, uint32_t *length);
void transport_records_drained(Transport *transport, uint32_t length);
uint32_t transport_send(Transport *transport, const uint8_t *records, uint32_t length);
const TransportStatus *transport_status(const Transport *transport);
bool transport_delete_held(const Transport *transport);
const char *transport_error_name(uint32_t error);
void transport_websocket_accept(const uint8_t *key, uint8_t *accept);

#endif
