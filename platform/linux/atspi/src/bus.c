#define _GNU_SOURCE 1

#include "bus.h"

#include <errno.h>
#include <poll.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

enum { auth_bytes = 128, uid_bytes = 24, serial_offset = 8 };

static const char unix_prefix[] = "unix:";
static const char ok_prefix[] = "OK ";
static const char begin_line[] = "BEGIN\r\n";

static bool address_value(const char *address, const char *key, char *value, size_t capacity) {
    const char *found = strstr(address, key);
    if (strncmp(address, unix_prefix, sizeof unix_prefix - 1) != 0 || found == NULL) {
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
    if (descriptor >= 0 && connect(descriptor, (struct sockaddr *)&place, size) != 0) {
        close(descriptor);
        descriptor = -1;
    }
    return descriptor;
}

static bool readable(int descriptor, int wait_ms) {
    struct pollfd watched = {descriptor, POLLIN, 0};
    return poll(&watched, 1, wait_ms) == 1 && (watched.revents & POLLIN) != 0;
}

static bool write_all(int descriptor, const uint8_t *data, size_t count) {
    while (count > 0) {
        ssize_t written = send(descriptor, data, count, MSG_NOSIGNAL);
        if (written <= 0) {
            return false;
        }
        data += written;
        count -= (size_t)written;
    }
    return true;
}

static bool read_line(int descriptor, char *line, size_t capacity) {
    size_t used = 0;
    while (used + 1 < capacity && readable(descriptor, bus_wait_ms)) {
        if (recv(descriptor, line + used, 1, 0) != 1) {
            return false;
        }
        used++;
        if (line[used - 1] == '\n') {
            line[used] = 0;
            return true;
        }
    }
    return false;
}

static bool authenticate(int descriptor) {
    char uid[uid_bytes];
    char request[auth_bytes] = {0};
    int digits = snprintf(uid, sizeof uid, "%u", (unsigned)getuid());
    int length = snprintf(request + 1, sizeof request - 1, "AUTH EXTERNAL ");
    for (int index = 0; index < digits; index++) {
        length += snprintf(request + 1 + length, sizeof request - 1 - (size_t)length, "%02x", (unsigned)(uint8_t)uid[index]);
    }
    length += snprintf(request + 1 + length, sizeof request - 1 - (size_t)length, "\r\n");
    char answer[auth_bytes];
    bool accepted = write_all(descriptor, (const uint8_t *)request, (size_t)length + 1) && read_line(descriptor, answer, sizeof answer);
    accepted = accepted && strncmp(answer, ok_prefix, sizeof ok_prefix - 1) == 0;
    return accepted && write_all(descriptor, (const uint8_t *)begin_line, sizeof begin_line - 1);
}

static bool hello(Bus *bus, DbusOut *out) {
    DbusMessage message = {dbus_call, bus_next_serial(bus), 0, "/org/freedesktop/DBus", "org.freedesktop.DBus", "Hello", "org.freedesktop.DBus", NULL, NULL};
    dbus_begin(out, &message);
    DbusHeader reply;
    if (!bus_call(bus, out, &reply)) {
        return false;
    }
    DbusIn reader = dbus_body(bus_message(bus), &reply);
    DbusText name = dbus_in_text(&reader);
    if (reader.bad || name.length >= bus_name_bytes) {
        return false;
    }
    memcpy(bus->name, name.text, name.length);
    bus->name[name.length] = 0;
    return true;
}

bool bus_connect(Bus *bus, const char *address, DbusOut *out) {
    bus->socket = open_socket(address);
    bus->serial = 0;
    bus->inbox_used = 0;
    bus->taken = 0;
    bus->name[0] = 0;
    if (bus->socket < 0 || !authenticate(bus->socket) || !hello(bus, out)) {
        bus_close(bus);
        return false;
    }
    return true;
}

void bus_close(Bus *bus) {
    if (bus->socket >= 0) {
        close(bus->socket);
    }
    bus->socket = -1;
}

uint32_t bus_next_serial(Bus *bus) {
    bus->serial = bus->serial == UINT32_MAX ? 1u : bus->serial + 1u;
    return bus->serial;
}

bool bus_send(Bus *bus, DbusOut *out) {
    if (bus->socket < 0 || !dbus_end(out)) {
        return false;
    }
    if (!write_all(bus->socket, out->bytes, out->length)) {
        bus_close(bus);
        return false;
    }
    return true;
}

static void drop_taken(Bus *bus) {
    memmove(bus->inbox, bus->inbox + bus->taken, bus->inbox_used - bus->taken);
    bus->inbox_used -= bus->taken;
    bus->taken = 0;
}

static bool fill(Bus *bus, bool wait) {
    if (bus->socket < 0 || bus->inbox_used == bus_inbox_bytes || (wait && !readable(bus->socket, bus_wait_ms))) {
        return false;
    }
    ssize_t count = recv(bus->socket, bus->inbox + bus->inbox_used, bus_inbox_bytes - bus->inbox_used, MSG_DONTWAIT);
    if (count == 0 || (count < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
        bus_close(bus);
    }
    bus->inbox_used += count > 0 ? (uint32_t)count : 0u;
    return count > 0;
}

bool bus_receive(Bus *bus, DbusHeader *header, bool wait) {
    drop_taken(bus);
    for (;;) {
        uint32_t size = dbus_size(bus->inbox, bus->inbox_used);
        if (size == UINT32_MAX || size > bus_inbox_bytes) {
            bus_close(bus);
            return false;
        }
        if (size > 0 && size <= bus->inbox_used) {
            bus->taken = size;
            return dbus_parse(bus->inbox, size, header);
        }
        if (!fill(bus, wait)) {
            return false;
        }
    }
}

const uint8_t *bus_message(const Bus *bus) {
    return bus->inbox;
}

bool bus_call(Bus *bus, DbusOut *out, DbusHeader *reply) {
    uint32_t serial = 0;
    memcpy(&serial, out->bytes + serial_offset, sizeof serial);
    if (!bus_send(bus, out)) {
        return false;
    }
    while (bus_receive(bus, reply, true)) {
        bool answer = (reply->kind == dbus_return || reply->kind == dbus_error) && reply->reply_serial == serial;
        if (answer) {
            return reply->kind == dbus_return;
        }
    }
    return false;
}
