#ifndef JUI_PLATFORM_LINUX_WAYLAND_WIRE_H
#define JUI_PLATFORM_LINUX_WAYLAND_WIRE_H

#include <stdbool.h>
#include <stdint.h>

enum wire_limits { wire_out_bytes = 4096, wire_in_bytes = 32768, wire_fd_capacity = 16, wire_header_bytes = 8, wire_word_bytes = 4 };

struct wire {
    int socket;
    uint8_t out[wire_out_bytes];
    uint32_t out_used;
    uint32_t message_start;
    int out_fds[wire_fd_capacity];
    uint32_t out_fd_count;
    uint8_t incoming[wire_in_bytes];
    uint32_t incoming_used;
    uint32_t incoming_read;
    int incoming_fds[wire_fd_capacity];
    uint32_t incoming_fd_count;
    bool failed;
};

struct wire_message {
    uint32_t object;
    uint32_t opcode;
    const uint8_t *body;
    uint32_t size;
    uint32_t read;
    bool bad;
};

struct wire_text {
    const char *bytes;
    uint32_t length;
};

bool wire_connect(struct wire *wire);
void wire_close(struct wire *wire);
void wire_begin(struct wire *wire, uint32_t object, uint32_t opcode);
void wire_uint(struct wire *wire, uint32_t value);
void wire_int(struct wire *wire, int32_t value);
void wire_string(struct wire *wire, const char *text);
void wire_fd(struct wire *wire, int file);
void wire_end(struct wire *wire);
bool wire_flush(struct wire *wire);
bool wire_receive(struct wire *wire);
bool wire_next(struct wire *wire, struct wire_message *message);
int wire_take_fd(struct wire *wire);
uint32_t message_uint(struct wire_message *message);
int32_t message_int(struct wire_message *message);
struct wire_text message_string(struct wire_message *message);
struct wire_text message_array(struct wire_message *message);

#endif
