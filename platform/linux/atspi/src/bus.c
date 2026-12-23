#define _GNU_SOURCE 1

#include "bus.h"

#include <errno.h>
#include <fcntl.h>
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

static int open_socket(const char *address, int flags) {
    struct sockaddr_un place = {.sun_family = AF_UNIX};
    char path[sizeof place.sun_path - 1];
    bool abstract = address_value(address, "abstract=", path, sizeof path);
    if (!abstract && !address_value(address, "path=", path, sizeof path)) {
        return -1;
    }
    size_t length = strlen(path);
    memcpy(place.sun_path + (abstract ? 1 : 0), path, length);
    socklen_t size = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + length + (abstract ? 1u : 0u));
    int descriptor = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | flags, 0);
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

static bool ask_authentication(int descriptor) {
    char uid[uid_bytes];
    char request[auth_bytes] = {0};
    int digits = snprintf(uid, sizeof uid, "%u", (unsigned)getuid());
    int length = snprintf(request + 1, sizeof request - 1, "AUTH EXTERNAL ");
    for (int index = 0; index < digits; index++) {
        length += snprintf(request + 1 + length, sizeof request - 1 - (size_t)length, "%02x", (unsigned)(uint8_t)uid[index]);
    }
    length += snprintf(request + 1 + length, sizeof request - 1 - (size_t)length, "\r\n");
    return write_all(descriptor, (const uint8_t *)request, (size_t)length + 1);
}

static bool begin_when_accepted(int descriptor, const char *answer) {
    return strncmp(answer, ok_prefix, sizeof ok_prefix - 1) == 0 && write_all(descriptor, (const uint8_t *)begin_line, sizeof begin_line - 1);
}

static bool authenticate(int descriptor) {
    char answer[auth_bytes];
    return ask_authentication(descriptor) && read_line(descriptor, answer, sizeof answer) && begin_when_accepted(descriptor, answer);
}

static void begin_hello(Bus *bus, DbusOut *out) {
    bus->hello_serial = bus_next_serial(bus);
    DbusMessage message = {dbus_call, bus->hello_serial, 0, "/org/freedesktop/DBus", "org.freedesktop.DBus", "Hello", "org.freedesktop.DBus", NULL, NULL};
    dbus_begin(out, &message);
}

static bool take_name(Bus *bus, const DbusHeader *reply) {
    DbusIn reader = dbus_body(bus_message(bus), reply);
    DbusText name = dbus_in_text(&reader);
    if (reader.bad || name.length >= bus_name_bytes) {
        return false;
    }
    memcpy(bus->name, name.text, name.length);
    bus->name[name.length] = 0;
    return true;
}

static bool hello(Bus *bus, DbusOut *out) {
    begin_hello(bus, out);
    DbusHeader reply;
    return bus_call(bus, out, &reply) && take_name(bus, &reply);
}

void bus_init(Bus *bus, uint8_t *inbox, uint32_t capacity) {
    memset(bus, 0, sizeof *bus);
    bus->socket = -1;
    bus->inbox = inbox;
    bus->capacity = capacity;
}

static void start_over(Bus *bus, int descriptor) {
    bus->socket = descriptor;
    bus->serial = 0;
    bus->inbox_used = 0;
    bus->taken = 0;
    bus->skip = 0;
    bus->reads_left = bus_step_reads;
    bus->name[0] = 0;
}

bool bus_connect(Bus *bus, const char *address, DbusOut *out) {
    start_over(bus, open_socket(address, 0));
    if (bus->socket < 0 || !authenticate(bus->socket) || !hello(bus, out)) {
        bus_close(bus);
        return false;
    }
    bus->opening = bus_ready;
    return true;
}

bool bus_open_start(Bus *bus, const char *address) {
    start_over(bus, open_socket(address, SOCK_NONBLOCK));
    bus->opening = bus_authenticating;
    if (bus->socket < 0 || !ask_authentication(bus->socket)) {
        bus_close(bus);
        return false;
    }
    return true;
}

static bool fill(Bus *bus, bool wait);

static void greet_when_accepted(Bus *bus, DbusOut *out) {
    while (bus->inbox_used < auth_bytes - 1 && memchr(bus->inbox, '\n', bus->inbox_used) == NULL) {
        if (!fill(bus, false)) {
            return;
        }
    }
    char answer[auth_bytes] = {0};
    memcpy(answer, bus->inbox, bus->inbox_used < auth_bytes - 1 ? bus->inbox_used : auth_bytes - 1);
    bus->inbox_used = 0;
    if (!begin_when_accepted(bus->socket, answer)) {
        bus_close(bus);
        return;
    }
    begin_hello(bus, out);
    bus->opening = bus_greeting;
    (void)bus_send(bus, out);
}

static void name_when_greeted(Bus *bus) {
    DbusHeader reply;
    while (bus_receive(bus, &reply, false)) {
        if (reply.reply_serial == bus->hello_serial && (reply.kind == dbus_return || reply.kind == dbus_error)) {
            if (reply.kind == dbus_return && take_name(bus, &reply)) {
                bus->opening = bus_ready;
            } else {
                bus_close(bus);
            }
            return;
        }
    }
}

enum bus_opening bus_open_step(Bus *bus, DbusOut *out) {
    if (bus->opening == bus_authenticating) {
        greet_when_accepted(bus, out);
    }
    if (bus->opening == bus_greeting) {
        name_when_greeted(bus);
    }
    return (enum bus_opening)bus->opening;
}

void bus_close(Bus *bus) {
    if (bus->socket >= 0) {
        close(bus->socket);
    }
    bus->socket = -1;
    bus->opening = bus_closed;
}

void bus_new_step(Bus *bus) {
    bus->reads_left = bus_step_reads;
}

bool bus_block(const Bus *bus) {
    int flags = fcntl(bus->socket, F_GETFL);
    return flags >= 0 && fcntl(bus->socket, F_SETFL, flags & ~O_NONBLOCK) == 0;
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

uint32_t bus_write_some(Bus *bus, const DbusOut *out, uint32_t sent) {
    while (bus->socket >= 0 && sent < out->length) {
        ssize_t written = send(bus->socket, out->bytes + sent, out->length - sent, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (written > 0) {
            sent += (uint32_t)written;
        } else if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
            break;
        } else {
            bus_close(bus);
        }
    }
    return sent;
}

static void drop_taken(Bus *bus) {
    memmove(bus->inbox, bus->inbox + bus->taken, bus->inbox_used - bus->taken);
    bus->inbox_used -= bus->taken;
    bus->taken = 0;
}

static bool may_read(Bus *bus, bool wait) {
    if (wait) {
        return readable(bus->socket, bus_wait_ms);
    }
    bool left = bus->reads_left > 0;
    bus->reads_left -= left ? 1u : 0u;
    return left;
}

static bool fill(Bus *bus, bool wait) {
    if (bus->socket < 0 || bus->inbox_used == bus->capacity || !may_read(bus, wait)) {
        return false;
    }
    ssize_t count = recv(bus->socket, bus->inbox + bus->inbox_used, bus->capacity - bus->inbox_used, MSG_DONTWAIT);
    if (count == 0 || (count < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
        bus_close(bus);
    }
    bus->inbox_used += count > 0 ? (uint32_t)count : 0u;
    return count > 0;
}

static void skip_read(Bus *bus) {
    uint32_t dropped = bus->skip < bus->inbox_used ? bus->skip : bus->inbox_used;
    memmove(bus->inbox, bus->inbox + dropped, bus->inbox_used - dropped);
    bus->inbox_used -= dropped;
    bus->skip -= dropped;
}

bool bus_receive(Bus *bus, DbusHeader *header, bool wait) {
    for (;;) {
        drop_taken(bus);
        skip_read(bus);
        uint32_t size = bus->skip > 0 ? 0u : dbus_size(bus->inbox, bus->inbox_used);
        if (size == UINT32_MAX) {
            bus_close(bus);
            return false;
        }
        if (size > bus->capacity) {
            bus->skip = size;
            continue;
        }
        if (size > 0 && size <= bus->inbox_used) {
            bus->taken = size;
            if (dbus_parse(bus->inbox, size, header)) {
                return true;
            }
            continue;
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
