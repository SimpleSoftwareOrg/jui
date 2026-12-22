#define _GNU_SOURCE 1

#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/atspi/portal.h"
#include "platform/linux/atspi/src/dbus.h"

enum {
    message_bytes = 4096,
    line_bytes = 256,
    path_bytes = 108,
    address_bytes = 256
};

static const char url_text[] = "https://example.org/pull/614?view=files";

static bool write_all(int descriptor, const uint8_t *bytes, uint32_t length) {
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

static bool read_line(int descriptor, char *line, uint32_t capacity) {
    for (uint32_t used = 0; used + 1 < capacity; used++) {
        ssize_t count = recv(descriptor, line + used, 1, 0);
        if (count != 1) {
            return false;
        }
        if (line[used] == '\n') {
            line[used + 1] = 0;
            return true;
        }
    }
    return false;
}

static uint32_t read_message(int descriptor, uint8_t *bytes, uint32_t capacity) {
    uint32_t used = 0;
    while (used < capacity) {
        ssize_t count = recv(descriptor, bytes + used, capacity - used, 0);
        if (count <= 0) {
            return 0;
        }
        used += (uint32_t)count;
        uint32_t size = dbus_size(bytes, used);
        if (size == UINT32_MAX) {
            return 0;
        }
        if (size > 0 && used >= size) {
            return size;
        }
    }
    return 0;
}

static bool send_reply(int descriptor, uint32_t serial, uint32_t answer, const char *signature, const char *text) {
    static DbusOut out;
    DbusMessage message = {dbus_return, serial, answer, NULL, NULL, NULL, NULL, NULL, signature};
    dbus_begin(&out, &message);
    dbus_text(&out, text);
    return dbus_end(&out) && write_all(descriptor, out.bytes, out.length);
}

static bool hello_answer(int descriptor, const uint8_t *bytes, uint32_t length) {
    DbusHeader header;
    memset(&header, 0, sizeof header);
    bool parsed = dbus_parse(bytes, length, &header);
    bool named = parsed && header.kind == dbus_call && dbus_equal(header.member, "Hello");
    return named && send_reply(descriptor, 1, header.serial, "s", ":1.42");
}

static bool open_uri_matches(const DbusHeader *header, const uint8_t *bytes) {
    bool named = header->kind == dbus_call && dbus_equal(header->path, "/org/freedesktop/portal/desktop") &&
                 dbus_equal(header->interface, "org.freedesktop.portal.OpenURI") && dbus_equal(header->member, "OpenURI") &&
                 dbus_equal(header->destination, "org.freedesktop.portal.Desktop") && dbus_equal(header->signature, "ssa{sv}");
    DbusIn reader = dbus_body(bytes, header);
    DbusText parent = dbus_in_text(&reader);
    DbusText uri = dbus_in_text(&reader);
    uint32_t options = dbus_in_u32(&reader);
    bool empty = parent.length == 0 && dbus_equal(uri, url_text) && options == 0 && !reader.bad;
    return named && empty;
}

static bool open_uri_answer(int descriptor, const uint8_t *bytes, uint32_t length) {
    DbusHeader header;
    memset(&header, 0, sizeof header);
    bool parsed = dbus_parse(bytes, length, &header);
    bool matches = parsed && open_uri_matches(&header, bytes);
    bool replied = matches && send_reply(descriptor, 2, header.serial, "o", "/org/freedesktop/portal/desktop/request/test/1");
    return replied;
}

static bool serve_peer(int listener) {
    int peer = accept(listener, NULL, NULL);
    if (peer < 0) {
        return false;
    }
    static char line[line_bytes];
    bool ready = read_line(peer, line, sizeof line) && strncmp(line, "\0AUTH EXTERNAL ", 15) == 0 &&
                 write_all(peer, (const uint8_t *)"OK 0123456789abcdef0123456789abcdef\r\n", 37) &&
                 read_line(peer, line, sizeof line) && strcmp(line, "BEGIN\r\n") == 0;
    static uint8_t message[message_bytes];
    uint32_t hello_length = ready ? read_message(peer, message, sizeof message) : 0;
    uint32_t open_length = hello_length > 0 && hello_answer(peer, message, hello_length) ? read_message(peer, message, sizeof message) : 0;
    bool done = open_length > 0 && open_uri_answer(peer, message, open_length);
    close(peer);
    return done;
}

static int listen_on(char *path, uint32_t path_cap, char *address, uint32_t address_cap) {
    const char *tmp = getenv("TMPDIR");
    const char *base = tmp != NULL && tmp[0] != 0 ? tmp : "/tmp";
    int written = snprintf(path, path_cap, "%s/jui-portal-%ld.sock", base, (long)getpid());
    if (written <= 0 || (uint32_t)written >= path_cap) {
        return -1;
    }
    (void)unlink(path);
    struct sockaddr_un place;
    memset(&place, 0, sizeof place);
    place.sun_family = AF_UNIX;
    memcpy(place.sun_path, path, strlen(path) + 1);
    int listener = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    bool bound = listener >= 0 && bind(listener, (const struct sockaddr *)&place, sizeof place) == 0 && listen(listener, 1) == 0;
    if (!bound) {
        if (listener >= 0) {
            close(listener);
        }
        return -1;
    }
    written = snprintf(address, address_cap, "unix:path=%s", path);
    if (written <= 0 || (uint32_t)written >= address_cap) {
        close(listener);
        return -1;
    }
    return listener;
}

static bool portal_call_checked(const char *url, bool *peer_good) {
    static char path[path_bytes];
    static char address[address_bytes];
    int listener = listen_on(path, sizeof path, address, sizeof address);
    if (listener < 0) {
        return false;
    }
    int ends[2];
    if (pipe(ends) != 0) {
        close(listener);
        (void)unlink(path);
        return false;
    }
    pid_t child = fork();
    if (child == 0) {
        close(ends[0]);
        alarm(5);
        bool served = serve_peer(listener);
        char byte = served ? '1' : '0';
        ssize_t written = write(ends[1], &byte, 1);
        (void)written;
        _exit(0);
    }
    close(ends[1]);
    close(listener);
    bool opened = child > 0 && portal_open_url(address, url, (uint32_t)strlen(url));
    (void)unlink(path);
    char byte = 0;
    ssize_t got = read(ends[0], &byte, 1);
    close(ends[0]);
    int status = 0;
    if (child > 0) {
        (void)waitpid(child, &status, 0);
    }
    *peer_good = got == 1 && byte == '1';
    return opened;
}

static void open_uri_call_carries_the_url(ctest_t *test) {
    bool peer_good = false;
    bool opened = portal_call_checked(url_text, &peer_good);
    CHECK(test, opened);
    CHECK(test, peer_good);
}

static void other_schemes_and_missing_address_do_not_call(ctest_t *test) {
    CHECK(test, !portal_open_url("unix:path=/nonexistent", "http://example.org/", sizeof "http://example.org/" - 1));
    CHECK(test, !portal_open_url("unix:path=/nonexistent", "javascript:alert(1)", sizeof "javascript:alert(1)" - 1));
    CHECK(test, !portal_open_url(NULL, url_text, sizeof url_text - 1));
}

CTEST_SUITE("linux_portal",
            {"open_uri_call_carries_the_url", open_uri_call_carries_the_url},
            {"other_schemes_and_missing_address_do_not_call", other_schemes_and_missing_address_do_not_call})
