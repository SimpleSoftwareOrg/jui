#include "platform/linux/atspi/portal.h"

#include <poll.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "platform/linux/atspi/src/dbus.h"

enum {
    portal_out_bytes = 2560,
    portal_in_bytes = 512,
    portal_line_bytes = 128,
    portal_wait_ms = 2000,
    portal_reply_serial = 1,
    portal_open_serial = 2,
    portal_call_serial = 1
};

static const char portal_address_prefix[] = "unix:";
static const char portal_ok_prefix[] = "OK ";
static const char portal_begin_line[] = "BEGIN\r\n";

static uint8_t portal_out[portal_out_bytes];
static uint32_t portal_out_used;
static uint8_t portal_in[portal_in_bytes];
static uint32_t portal_in_used;
static uint32_t portal_in_taken;
static uint32_t portal_in_size;
static bool portal_broken;

static uint8_t folded(uint8_t value) {
    bool upper = value >= 'A' && value <= 'Z';
    return upper ? (uint8_t)(value | 0x20u) : value;
}

static bool https_url(const char *url, uint32_t length) {
    static const char prefix[] = "https://";
    uint32_t start = 0;
    while (start < length && (uint8_t)url[start] <= 0x20u) {
        start++;
    }
    uint32_t wanted = (uint32_t)(sizeof prefix - 1);
    bool fits = length - start >= wanted;
    for (uint32_t index = 0; fits && index < wanted; index++) {
        fits = folded((uint8_t)url[start + index]) == (uint8_t)prefix[index];
    }
    return fits;
}

static void put_bytes(const void *bytes, uint32_t length) {
    bool fits = length <= portal_out_bytes - portal_out_used;
    portal_broken = portal_broken || !fits;
    if (fits) {
        memcpy(portal_out + portal_out_used, bytes, length);
        portal_out_used += length;
    }
}

static void put_byte(uint8_t value) {
    put_bytes(&value, 1);
}

static void align_to(uint32_t alignment) {
    while (portal_out_used % alignment != 0) {
        put_byte(0);
    }
}

static void put_u32(uint32_t value) {
    align_to(4);
    uint8_t bytes[4] = {(uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16), (uint8_t)(value >> 24)};
    put_bytes(bytes, sizeof bytes);
}

static void set_u32(uint32_t offset, uint32_t value) {
    if (offset + 4 > portal_out_bytes) {
        portal_broken = true;
        return;
    }
    uint8_t bytes[4] = {(uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16), (uint8_t)(value >> 24)};
    memcpy(portal_out + offset, bytes, sizeof bytes);
}

static void put_signature(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    put_byte((uint8_t)length);
    put_bytes(text, length);
    put_byte(0);
}

static void put_text(const char *text, uint32_t length) {
    put_u32(length);
    put_bytes(text, length);
    put_byte(0);
}

static void put_field_text(uint8_t code, const char *type, const char *text) {
    align_to(8);
    put_byte(code);
    put_signature(type);
    put_text(text, (uint32_t)strlen(text));
}

static void put_field_signature(uint8_t code, const char *text) {
    align_to(8);
    put_byte(code);
    put_signature("g");
    put_signature(text);
}

static void begin_call(uint32_t serial, const char *path, const char *interface, const char *member, const char *destination) {
    portal_out_used = 0;
    portal_broken = false;
    put_byte('l');
    put_byte(dbus_call);
    put_byte(0);
    put_byte(1);
    put_u32(0);
    put_u32(serial);
    put_u32(0);
    put_field_text(1, "o", path);
    put_field_text(2, "s", interface);
    put_field_text(3, "s", member);
    put_field_text(6, "s", destination);
}

static bool build_hello(void) {
    begin_call(portal_call_serial, "/org/freedesktop/DBus", "org.freedesktop.DBus", "Hello", "org.freedesktop.DBus");
    uint32_t fields = portal_out_used - 16;
    set_u32(12, fields);
    align_to(8);
    set_u32(4, 0);
    return !portal_broken;
}

static bool build_open_uri(const char *url, uint32_t url_length) {
    begin_call(portal_open_serial, "/org/freedesktop/portal/desktop", "org.freedesktop.portal.OpenURI", "OpenURI",
               "org.freedesktop.portal.Desktop");
    put_field_signature(8, "ssa{sv}");
    uint32_t fields = portal_out_used - 16;
    set_u32(12, fields);
    align_to(8);
    uint32_t body_at = portal_out_used;
    put_text("", 0);
    put_text(url, url_length);
    put_u32(0);
    set_u32(4, portal_out_used - body_at);
    return !portal_broken;
}

static bool send_all(int descriptor, const uint8_t *bytes, uint32_t length) {
    uint32_t sent = 0;
    while (sent < length) {
        ssize_t written = send(descriptor, bytes + sent, length - sent, MSG_NOSIGNAL);
        if (written <= 0) {
            return false;
        }
        sent += (uint32_t)written;
    }
    return true;
}

static bool readable(int descriptor) {
    struct pollfd watched = {descriptor, POLLIN, 0};
    return poll(&watched, 1, portal_wait_ms) == 1 && (watched.revents & POLLIN) != 0;
}

static bool read_auth_line(int descriptor, char *line) {
    for (uint32_t used = 0; used + 1 < portal_line_bytes; used++) {
        if (!readable(descriptor) || recv(descriptor, line + used, 1, 0) != 1) {
            return false;
        }
        if (line[used] == '\n') {
            line[used + 1] = 0;
            return true;
        }
    }
    return false;
}

static bool authenticate(int descriptor) {
    char request[portal_line_bytes] = {0};
    char answer[portal_line_bytes];
    char uid[24];
    int digits = snprintf(uid, sizeof uid, "%u", (unsigned)getuid());
    int length = snprintf(request + 1, sizeof request - 1, "AUTH EXTERNAL ");
    for (int index = 0; index < digits; index++) {
        length += snprintf(request + 1 + length, sizeof request - 1 - (size_t)length, "%02x", (unsigned)(uint8_t)uid[index]);
    }
    length += snprintf(request + 1 + length, sizeof request - 1 - (size_t)length, "\r\n");
    bool accepted = send_all(descriptor, (const uint8_t *)request, (uint32_t)length + 1) && read_auth_line(descriptor, answer);
    accepted = accepted && strncmp(answer, portal_ok_prefix, sizeof portal_ok_prefix - 1) == 0;
    return accepted && send_all(descriptor, (const uint8_t *)portal_begin_line, sizeof portal_begin_line - 1);
}

static bool read_message(int descriptor) {
    if (portal_in_taken > 0) {
        memmove(portal_in, portal_in + portal_in_taken, portal_in_used - portal_in_taken);
        portal_in_used -= portal_in_taken;
        portal_in_taken = 0;
    }
    while (portal_in_used < portal_in_bytes) {
        uint32_t size = portal_in_used >= dbus_fixed_bytes ? dbus_size(portal_in, portal_in_used) : 0;
        if (size == UINT32_MAX || size > portal_in_bytes) {
            return false;
        }
        if (size > 0 && portal_in_used >= size) {
            portal_in_size = size;
            portal_in_taken = size;
            return true;
        }
        if (!readable(descriptor)) {
            return false;
        }
        ssize_t count = recv(descriptor, portal_in + portal_in_used, portal_in_bytes - portal_in_used, 0);
        if (count <= 0) {
            return false;
        }
        portal_in_used += (uint32_t)count;
    }
    return false;
}

static bool read_reply(int descriptor, uint32_t serial) {
    for (uint32_t tries = 0; tries < 8; tries++) {
        if (!read_message(descriptor)) {
            return false;
        }
        DbusHeader header;
        memset(&header, 0, sizeof header);
        if (!dbus_parse(portal_in, portal_in_size, &header)) {
            return false;
        }
        if (header.reply_serial == serial) {
            return header.kind == dbus_return;
        }
    }
    return false;
}

static bool address_value(const char *address, const char *key, char *value, size_t capacity) {
    const char *found = strstr(address, key);
    if (strncmp(address, portal_address_prefix, sizeof portal_address_prefix - 1) != 0 || found == NULL) {
        return false;
    }
    found += strlen(key);
    size_t length = strcspn(found, ",;");
    if (length == 0 || length >= capacity) {
        return false;
    }
    memcpy(value, found, length);
    value[length] = 0;
    return true;
}

static int open_socket(const char *address) {
    struct sockaddr_un place = {.sun_family = AF_UNIX};
    char path[sizeof place.sun_path - 1];
    bool abstract = address_value(address, "abstract=", path, sizeof path);
    if (!abstract && !address_value(address, "path=", path, sizeof path)) {
        return -1;
    }
    size_t length = strlen(path);
    memcpy(place.sun_path + (abstract ? 1 : 0), path, length);
    socklen_t size = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + length + (abstract ? 1u : 0u));
    int descriptor = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (descriptor >= 0 && connect(descriptor, (const struct sockaddr *)&place, size) != 0) {
        close(descriptor);
        descriptor = -1;
    }
    return descriptor;
}

bool portal_open_url(const char *session_address, const char *url, uint32_t url_length) {
    if (session_address == NULL || url == NULL || !https_url(url, url_length)) {
        return false;
    }
    int descriptor = open_socket(session_address);
    if (descriptor < 0) {
        return false;
    }
    bool opened = authenticate(descriptor);
    if (opened) {
        opened = build_hello() && send_all(descriptor, portal_out, portal_out_used) && read_reply(descriptor, portal_reply_serial);
    }
    if (opened) {
        opened = build_open_uri(url, url_length) && send_all(descriptor, portal_out, portal_out_used) &&
                 read_reply(descriptor, portal_open_serial);
    }
    close(descriptor);
    return opened;
}
