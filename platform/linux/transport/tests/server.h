#ifndef JUI_PLATFORM_LINUX_TRANSPORT_TESTS_SERVER_H
#define JUI_PLATFORM_LINUX_TRANSPORT_TESTS_SERVER_H

#include <stdbool.h>
#include <stdint.h>

enum { server_request_bytes = 262144, server_frame_bytes = 65536, server_unix_path_bytes = 108 };

typedef struct {
    int32_t listener;
    int32_t peer;
    uint32_t port;
    uint32_t accepted;
    uint32_t used;
    bool hung_up;
    const uint8_t *pending;
    uint32_t pending_left;
    char unix_path[server_unix_path_bytes];
    uint8_t request[server_request_bytes];
} TestServer;

typedef struct {
    uint32_t opcode;
    bool final;
    bool masked;
    uint32_t length;
    uint8_t payload[server_frame_bytes];
} TestFrame;

bool server_open(TestServer *server);
bool server_open_unix(TestServer *server, const char *path);
void server_close(TestServer *server);
void server_poll(TestServer *server);
bool server_send(TestServer *server, const void *bytes, uint32_t length);
void server_queue(TestServer *server, const void *bytes, uint32_t length);
bool server_say(TestServer *server, const char *text);
void server_hang_up(TestServer *server);
uint32_t server_head_length(const TestServer *server);
bool server_has(const TestServer *server, const char *text);
void server_take(TestServer *server, uint32_t length);
bool server_handshake(TestServer *server);
bool server_frame(TestServer *server, uint32_t opcode, bool final, const void *payload, uint32_t length);
bool server_read_frame(TestServer *server, TestFrame *frame);

#endif
