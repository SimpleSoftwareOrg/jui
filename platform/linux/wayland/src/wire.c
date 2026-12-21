#define _GNU_SOURCE 1

#include "platform/linux/wayland/src/wire.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

enum { size_shift = 16, opcode_mask = 0xFFFF, word_mask = 3, path_bytes = 108 };

static bool socket_path(char *path) {
    const char *display = getenv("WAYLAND_DISPLAY");
    const char *runtime = getenv("XDG_RUNTIME_DIR");
    display = display == NULL ? "wayland-0" : display;
    int written = display[0] == '/' ? snprintf(path, path_bytes, "%s", display) : snprintf(path, path_bytes, "%s/%s", runtime == NULL ? "" : runtime, display);
    return written > 0 && written < path_bytes && (display[0] == '/' || runtime != NULL);
}

bool wire_connect(struct wire *wire) {
    memset(wire, 0, sizeof *wire);
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    if (!socket_path(address.sun_path)) {
        return false;
    }
    wire->socket = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (wire->socket < 0) {
        return false;
    }
    if (connect(wire->socket, (const struct sockaddr *)&address, sizeof address) != 0) {
        close(wire->socket);
        wire->socket = -1;
        return false;
    }
    return true;
}

void wire_close(struct wire *wire) {
    for (uint32_t index = 0; index < wire->incoming_fd_count; index++) {
        close(wire->incoming_fds[index]);
    }
    if (wire->socket >= 0) {
        close(wire->socket);
    }
    wire->socket = -1;
}

static void put_word(struct wire *wire, uint32_t value) {
    if (wire->out_used + wire_word_bytes > wire_out_bytes) {
        wire->failed = true;
        return;
    }
    memcpy(wire->out + wire->out_used, &value, wire_word_bytes);
    wire->out_used += wire_word_bytes;
}

void wire_begin(struct wire *wire, uint32_t object, uint32_t opcode) {
    if (wire->out_used > wire_out_bytes / 2) {
        wire_flush(wire);
    }
    wire->message_start = wire->out_used;
    put_word(wire, object);
    put_word(wire, opcode);
}

void wire_uint(struct wire *wire, uint32_t value) {
    put_word(wire, value);
}

void wire_int(struct wire *wire, int32_t value) {
    put_word(wire, (uint32_t)value);
}

void wire_string(struct wire *wire, const char *text) {
    uint32_t length = (uint32_t)strlen(text) + 1;
    uint32_t padded = (length + word_mask) & ~(uint32_t)word_mask;
    put_word(wire, length);
    if (wire->failed || wire->out_used + padded > wire_out_bytes) {
        wire->failed = true;
        return;
    }
    memset(wire->out + wire->out_used, 0, padded);
    memcpy(wire->out + wire->out_used, text, length);
    wire->out_used += padded;
}

void wire_fd(struct wire *wire, int file) {
    if (wire->out_fd_count == wire_fd_capacity) {
        wire->failed = true;
        return;
    }
    wire->out_fds[wire->out_fd_count] = file;
    wire->out_fd_count++;
}

void wire_end(struct wire *wire) {
    if (wire->failed) {
        return;
    }
    uint32_t opcode = 0;
    memcpy(&opcode, wire->out + wire->message_start + wire_word_bytes, wire_word_bytes);
    uint32_t header = (wire->out_used - wire->message_start) << size_shift | (opcode & opcode_mask);
    memcpy(wire->out + wire->message_start + wire_word_bytes, &header, wire_word_bytes);
}

static void attach_fds(struct msghdr *header, char *control, size_t control_bytes, const struct wire *wire) {
    size_t bytes = sizeof(int) * wire->out_fd_count;
    header->msg_control = control;
    header->msg_controllen = CMSG_SPACE(bytes);
    memset(control, 0, control_bytes);
    struct cmsghdr *entry = CMSG_FIRSTHDR(header);
    entry->cmsg_level = SOL_SOCKET;
    entry->cmsg_type = SCM_RIGHTS;
    entry->cmsg_len = CMSG_LEN(bytes);
    memcpy(CMSG_DATA(entry), wire->out_fds, bytes);
}

bool wire_flush(struct wire *wire) {
    if (wire->out_used == 0) {
        return !wire->failed;
    }
    struct iovec vector = {wire->out, wire->out_used};
    struct msghdr header = {.msg_iov = &vector, .msg_iovlen = 1};
    char control[CMSG_SPACE(sizeof(int) * wire_fd_capacity)];
    if (wire->out_fd_count > 0) {
        attach_fds(&header, control, sizeof control, wire);
    }
    ssize_t sent = sendmsg(wire->socket, &header, MSG_NOSIGNAL);
    wire->failed = wire->failed || sent != (ssize_t)wire->out_used;
    wire->out_used = 0;
    wire->out_fd_count = 0;
    return !wire->failed;
}

static void keep_fds(struct wire *wire, struct msghdr *header) {
    for (struct cmsghdr *entry = CMSG_FIRSTHDR(header); entry != NULL; entry = CMSG_NXTHDR(header, entry)) {
        if (entry->cmsg_level != SOL_SOCKET || entry->cmsg_type != SCM_RIGHTS) {
            continue;
        }
        size_t count = (entry->cmsg_len - CMSG_LEN(0)) / sizeof(int);
        for (size_t index = 0; index < count; index++) {
            int file = -1;
            memcpy(&file, CMSG_DATA(entry) + index * sizeof(int), sizeof(int));
            if (wire->incoming_fd_count < wire_fd_capacity) {
                wire->incoming_fds[wire->incoming_fd_count++] = file;
            } else {
                close(file);
            }
        }
    }
}

static void compact(struct wire *wire) {
    memmove(wire->incoming, wire->incoming + wire->incoming_read, wire->incoming_used - wire->incoming_read);
    wire->incoming_used -= wire->incoming_read;
    wire->incoming_read = 0;
}

bool wire_receive(struct wire *wire) {
    compact(wire);
    struct iovec vector = {wire->incoming + wire->incoming_used, wire_in_bytes - wire->incoming_used};
    char control[CMSG_SPACE(sizeof(int) * wire_fd_capacity)];
    struct msghdr header = {.msg_iov = &vector, .msg_iovlen = 1, .msg_control = control, .msg_controllen = sizeof control};
    ssize_t received = recvmsg(wire->socket, &header, MSG_DONTWAIT | MSG_CMSG_CLOEXEC);
    if (received < 0) {
        return errno == EAGAIN || errno == EINTR;
    }
    if (received == 0) {
        return false;
    }
    keep_fds(wire, &header);
    wire->incoming_used += (uint32_t)received;
    return true;
}

bool wire_next(struct wire *wire, struct wire_message *message) {
    uint32_t available = wire->incoming_used - wire->incoming_read;
    if (available < wire_header_bytes) {
        return false;
    }
    uint32_t words[2];
    memcpy(words, wire->incoming + wire->incoming_read, wire_header_bytes);
    uint32_t size = words[1] >> size_shift;
    if (size < wire_header_bytes || size > available) {
        wire->failed = size < wire_header_bytes;
        return false;
    }
    *message = (struct wire_message){words[0], words[1] & opcode_mask, wire->incoming + wire->incoming_read + wire_header_bytes, size - wire_header_bytes, 0, false};
    wire->incoming_read += size;
    return true;
}

int wire_take_fd(struct wire *wire) {
    if (wire->incoming_fd_count == 0) {
        return -1;
    }
    int file = wire->incoming_fds[0];
    wire->incoming_fd_count--;
    memmove(wire->incoming_fds, wire->incoming_fds + 1, sizeof(int) * wire->incoming_fd_count);
    return file;
}

uint32_t message_uint(struct wire_message *message) {
    if (message->read + wire_word_bytes > message->size) {
        message->bad = true;
        return 0;
    }
    uint32_t value = 0;
    memcpy(&value, message->body + message->read, wire_word_bytes);
    message->read += wire_word_bytes;
    return value;
}

int32_t message_int(struct wire_message *message) {
    return (int32_t)message_uint(message);
}

struct wire_text message_array(struct wire_message *message) {
    uint32_t length = message_uint(message);
    uint32_t padded = (length + word_mask) & ~(uint32_t)word_mask;
    struct wire_text text = {NULL, 0};
    if (message->bad || padded < length || message->read + padded > message->size) {
        message->bad = true;
        return text;
    }
    text.bytes = (const char *)(message->body + message->read);
    text.length = length;
    message->read += padded;
    return text;
}

struct wire_text message_string(struct wire_message *message) {
    struct wire_text text = message_array(message);
    text.length = text.length > 0 ? text.length - 1 : 0;
    return text;
}
