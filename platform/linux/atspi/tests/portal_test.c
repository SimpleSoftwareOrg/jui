#define _GNU_SOURCE 1

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/atspi/portal.h"
#include "platform/linux/atspi/src/bus.h"
#include "platform/linux/atspi/src/dbus.h"
#include "platform/linux/atspi/src/shared.h"

enum { peer_bytes = 262144, said_bytes = 4096, handle_bytes = 128, url_room = 2100, long_url = 2048, field_reply_code = 6, field_sender_code = 7 };

static const char owner[] = ":1.5";
static const char request_interface[] = "org.freedesktop.portal.Request";

static struct {
    int listener;
    int peer;
    uint32_t used;
    uint32_t taken;
    uint32_t serial;
    uint8_t inbox[peer_bytes];
} peer;

static DbusOut reply;
static DbusHeader got;
static char address[handle_bytes];
static char said[said_bytes];
static char url[url_room];
static uint64_t now;

static JuiBytes link_of(uint32_t length) {
    static const char start[] = "https://example.org/";
    memset(url, 'a', sizeof url);
    memcpy(url, start, sizeof start - 1);
    return (JuiBytes){(const uint8_t *)url, length};
}

static JuiBytes none(void) {
    return (JuiBytes){NULL, 0};
}

static bool step(JuiBytes link) {
    int kept = dup(STDERR_FILENO);
    FILE *file = tmpfile();
    (void)dup2(fileno(file), STDERR_FILENO);
    bool taken = portal_step(now, link);
    (void)fflush(stderr);
    (void)dup2(kept, STDERR_FILENO);
    close(kept);
    size_t before = strlen(said);
    rewind(file);
    said[before + fread(said + before, 1, sizeof said - 1 - before, file)] = 0;
    (void)fclose(file);
    return taken;
}

static uint32_t lines(void) {
    uint32_t count = 0;
    for (const char *spot = said; (spot = strchr(spot, '\n')) != NULL; spot++) {
        count++;
    }
    return count;
}

static void bus_listen(void) {
    static uint32_t round;
    struct sockaddr_un place = {.sun_family = AF_UNIX};
    int length = snprintf(place.sun_path + 1, sizeof place.sun_path - 1, "jui-portal-test-%d-%u", (int)getpid(), ++round);
    if (peer.listener > 0) {
        close(peer.listener);
    }
    if (peer.peer > 0) {
        close(peer.peer);
    }
    peer.peer = -1;
    peer.listener = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    (void)bind(peer.listener, (struct sockaddr *)&place, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + (size_t)length));
    (void)listen(peer.listener, 4);
    (void)snprintf(address, sizeof address, "unix:abstract=%s", place.sun_path + 1);
    memset(said, 0, sizeof said);
    peer.used = 0;
    peer.taken = 0;
    peer.serial = 0;
    now = 1;
    portal_open(address);
}

static void peer_fill(uint32_t most) {
    uint32_t room = peer_bytes - peer.used;
    ssize_t count = recv(peer.peer, peer.inbox + peer.used, most < room ? most : room, MSG_DONTWAIT);
    peer.used += count > 0 ? (uint32_t)count : 0u;
}

static void peer_skip_line(void) {
    uint8_t *end = memchr(peer.inbox + peer.taken, '\n', peer.used - peer.taken);
    peer.taken = end != NULL ? (uint32_t)(end + 1 - peer.inbox) : peer.taken;
}

static bool peer_next(const uint8_t **message) {
    peer_fill(peer_bytes);
    const uint8_t *spot = peer.inbox + peer.taken;
    uint32_t size = dbus_size(spot, peer.used - peer.taken);
    if (size == 0 || size == UINT32_MAX || size > peer.used - peer.taken || !dbus_parse(spot, size, &got)) {
        return false;
    }
    *message = spot;
    peer.taken += size;
    return true;
}

static void peer_write(const void *data, size_t count) {
    (void)send(peer.peer, data, count, MSG_NOSIGNAL);
}

static void from(DbusMessage message, const char *sender) {
    message.serial = ++peer.serial;
    message.destination = sender;
    dbus_begin(&reply, &message);
}

static void deliver(void) {
    (void)dbus_end(&reply);
    for (uint32_t spot = dbus_fixed_bytes; spot + 4 < reply.body_at; spot += 8) {
        if (reply.bytes[spot] == field_reply_code && reply.bytes[spot + 1] == 1 && reply.bytes[spot + 2] == 's') {
            reply.bytes[spot] = field_sender_code;
        }
    }
    peer_write(reply.bytes, reply.length);
}

static void greet(void) {
    const uint8_t *message = NULL;
    peer.peer = accept4(peer.listener, NULL, NULL, SOCK_CLOEXEC);
    peer_fill(peer_bytes);
    peer_skip_line();
    peer_write("OK 0\r\n", 6);
    (void)step(link_of(0));
    peer_fill(peer_bytes);
    peer_skip_line();
    (void)peer_next(&message);
    from((DbusMessage){dbus_return, 0, got.serial, NULL, NULL, NULL, NULL, NULL, "s"}, "org.freedesktop.DBus");
    dbus_text(&reply, ":1.9");
    deliver();
}

static bool open_and_send(JuiBytes link) {
    bool early = step(link);
    greet();
    return !early && step(link);
}

static DbusText skip_field_value(DbusIn *reader, uint8_t type) {
    if (type == 'u') {
        (void)dbus_in_u32(reader);
        return (DbusText){NULL, 0};
    }
    if (type == 'g') {
        reader->bad = reader->bad || reader->offset >= reader->length;
        uint8_t size = reader->bad ? 0u : reader->bytes[reader->offset++];
        reader->bad = reader->bad || (uint32_t)size >= reader->length - reader->offset;
        reader->offset += reader->bad ? 0u : (uint32_t)size + 1u;
        return (DbusText){NULL, 0};
    }
    return dbus_in_text(reader);
}

static DbusText header_destination(const uint8_t *message, uint32_t total) {
    uint32_t fields_length = 0;
    memcpy(&fields_length, message + 12, sizeof fields_length);
    uint32_t end = dbus_fixed_bytes + fields_length;
    DbusIn reader = {message, end <= total ? end : total, dbus_fixed_bytes, end > total};
    while (!reader.bad && reader.offset < reader.length) {
        reader.offset = (reader.offset + 7u) / 8u * 8u;
        if (reader.offset >= reader.length || reader.length - reader.offset < 3) {
            return (DbusText){NULL, 0};
        }
        uint8_t code = reader.bytes[reader.offset++];
        uint8_t sig_length = reader.bytes[reader.offset++];
        uint8_t type = reader.bytes[reader.offset];
        if (sig_length + 1u > reader.length - reader.offset) {
            return (DbusText){NULL, 0};
        }
        reader.offset += (uint32_t)sig_length + 1u;
        DbusText value = skip_field_value(&reader, type);
        if (code == dbus_field_destination) {
            return !reader.bad && type == 's' ? value : (DbusText){NULL, 0};
        }
    }
    return (DbusText){NULL, 0};
}

static bool uri_is(const uint8_t *message, JuiBytes link) {
    DbusIn reader = dbus_body(message, &got);
    DbusText parent = dbus_in_text(&reader);
    DbusText address_sent = dbus_in_text(&reader);
    uint32_t array = dbus_in_u32(&reader);
    reader.offset = (reader.offset + 7u) / 8u * 8u;
    uint32_t start = reader.offset;
    DbusText key = reader.offset <= reader.length ? dbus_in_text(&reader) : (DbusText){NULL, 0};
    bool variant = !reader.bad && reader.offset <= reader.length && reader.length - reader.offset >= 3 && reader.bytes[reader.offset] == 1 &&
                   reader.bytes[reader.offset + 1] == 's' && reader.bytes[reader.offset + 2] == 0;
    reader.offset += variant ? 3u : 0u;
    DbusText token = variant ? dbus_in_text(&reader) : (DbusText){NULL, 0};
    return !reader.bad && parent.length == 0 && address_sent.length == link.length && memcmp(address_sent.text, link.bytes, link.length) == 0 &&
           variant && dbus_equal(key, "handle_token") && token.length > 3 && reader.offset - start == array && reader.offset == reader.length;
}

static bool next_call(JuiBytes link, uint32_t *serial) {
    const uint8_t *message = NULL;
    while (peer_next(&message)) {
        if (dbus_equal(got.member, "OpenURI")) {
            *serial = got.serial;
            DbusText destination = header_destination(message, got.total);
            bool metadata = got.kind == dbus_call && dbus_equal(destination, "org.freedesktop.portal.Desktop") &&
                            dbus_equal(got.path, "/org/freedesktop/portal/desktop") &&
                            dbus_equal(got.interface, "org.freedesktop.portal.OpenURI") && dbus_equal(got.signature, "ssa{sv}");
            return metadata && uri_is(message, link);
        }
    }
    return false;
}

static void answer(uint32_t serial, const char *path) {
    from((DbusMessage){dbus_return, 0, serial, NULL, NULL, NULL, NULL, NULL, "o"}, owner);
    dbus_text(&reply, path);
    deliver();
}

static void respond(const char *sender, const char *path, uint32_t code) {
    from((DbusMessage){dbus_signal, 0, 0, path, request_interface, "Response", NULL, NULL, "ua{sv}"}, sender);
    dbus_u32(&reply, code);
    dbus_open(&reply, sizeof(uint64_t));
    dbus_close(&reply);
    deliver();
}

static const char first_path[] = "/org/freedesktop/portal/desktop/request/1_9/other";
static const char second_path[] = "/org/freedesktop/portal/desktop/request/1_9/second";

static void links_of_every_length_arrive_whole(ctest_t *test) {
    static const uint32_t lengths[] = {long_url, 2047, 1025, 68, 67, 66, 65, 21};
    uint32_t serial = 0;
    bus_listen();
    for (uint32_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        JuiBytes link = link_of(lengths[index]);
        CHECK(test, index == 0 ? open_and_send(link) : step(link));
        CHECK(test, next_call(link, &serial));
        answer(serial, first_path);
        (void)step(none());
        respond(owner, first_path, 0);
        (void)step(none());
    }
    CHECK_EQ_U64(test, lines(), 0);
    CHECK(test, portal_descriptor() >= 0 && portal_events() == 1 && portal_deadline() == 0);
}

static uint32_t waiting_on(ctest_t *test, const char *path) {
    uint32_t serial = 0;
    JuiBytes link = link_of(30);
    bus_listen();
    CHECK(test, open_and_send(link));
    CHECK(test, next_call(link, &serial));
    answer(serial, path);
    (void)step(none());
    return serial;
}

static void a_dialog_may_take_its_time(ctest_t *test) {
    (void)waiting_on(test, first_path);
    now += 6ull * portal_wait_micros;
    (void)step(none());
    CHECK(test, portal_descriptor() >= 0 && portal_deadline() == 0);
    CHECK_EQ_U64(test, lines(), 0);
}

static void only_our_response_counts(ctest_t *test) {
    (void)waiting_on(test, first_path);
    respond(":1.6", first_path, 2);
    respond(owner, second_path, 2);
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 0);
    respond(owner, first_path, 2);
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 1);
    CHECK(test, strstr(said, "example.org") == NULL);
}

static void a_cancelled_dialog_says_nothing(ctest_t *test) {
    (void)waiting_on(test, first_path);
    respond(owner, first_path, 1);
    (void)step(none());
    respond(owner, first_path, 2);
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 0);
}

static void a_second_link_is_sent_at_once(ctest_t *test) {
    uint32_t serial = 0;
    (void)waiting_on(test, first_path);
    JuiBytes link = link_of(40);
    CHECK(test, step(link));
    CHECK(test, next_call(link, &serial));
    answer(serial, second_path);
    respond(owner, first_path, 2);
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 0);
    respond(owner, second_path, 2);
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 1);
}

static void a_long_message_does_not_swallow_the_response(ctest_t *test) {
    static char padding[3000];
    memset(padding, 'x', sizeof padding - 1);
    (void)waiting_on(test, first_path);
    from((DbusMessage){dbus_signal, 0, 0, second_path, request_interface, "Response", NULL, NULL, "s"}, owner);
    dbus_text(&reply, padding);
    deliver();
    respond(owner, first_path, 2);
    (void)step(none());
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 1);
}

static void spoil_a_field(void) {
    for (uint32_t spot = dbus_fixed_bytes; spot + 4 < reply.body_at; spot += 8) {
        if (reply.bytes[spot] == dbus_field_member && reply.bytes[spot + 1] == 1 && reply.bytes[spot + 2] == 's') {
            reply.bytes[spot + 2] = 'y';
        }
    }
}

static void a_message_that_does_not_parse_does_not_hold_up_the_next(ctest_t *test) {
    (void)waiting_on(test, first_path);
    from((DbusMessage){dbus_signal, 0, 0, second_path, request_interface, "Response", NULL, NULL, "s"}, owner);
    dbus_text(&reply, "");
    (void)dbus_end(&reply);
    spoil_a_field();
    peer_write(reply.bytes, reply.length);
    respond(owner, first_path, 2);
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 1);
}

static void a_silent_portal_is_given_up_once(ctest_t *test) {
    uint32_t serial = 0;
    JuiBytes link = link_of(30);
    bus_listen();
    CHECK(test, open_and_send(link));
    CHECK(test, next_call(link, &serial));
    now += portal_wait_micros - 1;
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 0);
    now += 1;
    CHECK(test, !step(none()));
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 1);
    CHECK(test, portal_descriptor() < 0 && portal_events() == 0 && portal_deadline() == 0);
}

static void a_silent_bus_drops_the_waiting_link(ctest_t *test) {
    JuiBytes link = link_of(30);
    bus_listen();
    CHECK(test, !step(link));
    now += portal_wait_micros;
    CHECK(test, step(link));
    CHECK_EQ_U64(test, lines(), 1);
}

static void without_a_bus_the_link_is_dropped(ctest_t *test) {
    memset(said, 0, sizeof said);
    portal_open(NULL);
    CHECK(test, step(link_of(30)));
    portal_open("unix:abstract=jui-portal-test-nobody");
    CHECK(test, step(link_of(30)));
    CHECK_EQ_U64(test, lines(), 2);
}

static void a_refusal_leaves_the_connection_usable(ctest_t *test) {
    static char why[900];
    uint32_t serial = 0;
    JuiBytes link = link_of(30);
    memset(why, 'e', sizeof why - 1);
    bus_listen();
    CHECK(test, open_and_send(link));
    CHECK(test, next_call(link, &serial));
    from((DbusMessage){dbus_error, 0, serial, NULL, NULL, NULL, NULL, "org.freedesktop.DBus.Error.ServiceUnknown", "s"}, owner);
    dbus_text(&reply, why);
    deliver();
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 1);
    CHECK(test, step(link));
    CHECK(test, next_call(link, &serial));
    from((DbusMessage){dbus_return, 0, serial, NULL, NULL, NULL, NULL, NULL, NULL}, owner);
    deliver();
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 2);
}

static void a_bus_that_closes_while_idle_is_opened_again(ctest_t *test) {
    uint32_t serial = 0;
    JuiBytes link = link_of(30);
    (void)waiting_on(test, first_path);
    respond(owner, first_path, 0);
    (void)step(none());
    close(peer.peer);
    peer.peer = -1;
    (void)step(none());
    CHECK(test, portal_descriptor() < 0 && lines() == 0);
    peer.used = 0;
    peer.taken = 0;
    CHECK(test, open_and_send(link));
    CHECK(test, next_call(link, &serial));
    CHECK_EQ_U64(test, lines(), 0);
}

static uint32_t queued;

static JuiBytes next_queued(void) {
    return queued > 0 ? link_of(30) : none();
}

static void take_queued(void) {
    queued -= queued > 0 ? 1u : 0u;
}

static void drain(void) {
    int kept = dup(STDERR_FILENO);
    FILE *file = tmpfile();
    (void)dup2(fileno(file), STDERR_FILENO);
    portal_drain(now, (PortalQueue){next_queued, take_queued});
    (void)fflush(stderr);
    (void)dup2(kept, STDERR_FILENO);
    close(kept);
    size_t before = strlen(said);
    rewind(file);
    said[before + fread(said + before, 1, sizeof said - 1 - before, file)] = 0;
    (void)fclose(file);
}

static void two_links_on_a_silent_bus_are_each_given_up(ctest_t *test) {
    bus_listen();
    queued = 2;
    drain();
    CHECK_EQ_U64(test, queued, 2);
    now += portal_wait_micros;
    drain();
    CHECK_EQ_U64(test, queued, 1);
    CHECK(test, portal_deadline() != 0);
    now += portal_wait_micros;
    drain();
    CHECK(test, queued == 0 && portal_deadline() == 0 && portal_descriptor() < 0);
    CHECK_EQ_U64(test, lines(), 2);
}

static void two_links_on_a_dying_bus_are_each_given_up(ctest_t *test) {
    bus_listen();
    queued = 2;
    drain();
    for (uint32_t round = 0; round < 2; round++) {
        close(accept4(peer.listener, NULL, NULL, SOCK_CLOEXEC));
        drain();
        CHECK_EQ_U64(test, queued, 1 - round);
    }
    CHECK(test, portal_deadline() == 0 && portal_descriptor() < 0);
    CHECK_EQ_U64(test, lines(), 2);
}

static void flood(uint32_t messages) {
    static char padding[600];
    memset(padding, 'x', sizeof padding - 1);
    for (uint32_t message = 0; message < messages; message++) {
        from((DbusMessage){dbus_signal, 0, 0, second_path, request_interface, "Response", NULL, NULL, "s"}, ":1.6");
        dbus_text(&reply, padding);
        deliver();
    }
}

static void a_flood_ends_a_step_and_the_response_is_heard_later(ctest_t *test) {
    (void)waiting_on(test, first_path);
    flood(60);
    respond(owner, first_path, 2);
    (void)step(none());
    CHECK_EQ_U64(test, lines(), 0);
    CHECK(test, portal_descriptor() >= 0 && portal_events() == 1);
    for (uint32_t round = 0; round < 60 && lines() == 0; round++) {
        (void)step(none());
    }
    CHECK_EQ_U64(test, lines(), 1);
}

static uint32_t taken_in_a_step(Bus *bus) {
    DbusHeader header;
    uint32_t count = 0;
    bus_new_step(bus);
    while (bus_receive(bus, &header, false)) {
        count++;
    }
    return count;
}

static void reads_are_limited_and_what_was_read_is_all_handled(ctest_t *test) {
    static Bus reader;
    static uint8_t inbox[256];
    DbusMessage message = {dbus_signal, 1, 0, "/a", "b.c", "D", NULL, NULL, NULL};
    int pair[2];
    CHECK(test, socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    bus_init(&reader, inbox, sizeof inbox);
    reader.socket = pair[0];
    dbus_begin(&reply, &message);
    (void)dbus_end(&reply);
    const uint32_t sent = 100;
    for (uint32_t index = 0; index < sent; index++) {
        (void)send(pair[1], reply.bytes, reply.length, MSG_NOSIGNAL);
    }
    uint32_t first = taken_in_a_step(&reader);
    CHECK(test, first > 0 && first <= bus_step_reads * sizeof inbox / reply.length + 1);
    CHECK(test, dbus_size(inbox + reader.taken, reader.inbox_used - reader.taken) == 0 ||
                    dbus_size(inbox + reader.taken, reader.inbox_used - reader.taken) > reader.inbox_used - reader.taken);
    uint32_t total = first;
    for (uint32_t round = 0; round < sent && total < sent; round++) {
        total += taken_in_a_step(&reader);
    }
    CHECK_EQ_U64(test, total, sent);
    close(pair[0]);
    close(pair[1]);
}

static void screen_reader_says(Bus *reader) {
    DbusMessage message = {dbus_signal, 77, 0, "/org/a11y/atspi/accessible/root", "org.a11y.atspi.Event.Object", "StateChanged", NULL, NULL, "s"};
    dbus_begin(atspi_buffer(), &message);
    dbus_text(atspi_buffer(), "focused");
    (void)bus_send(reader, atspi_buffer());
}

static bool reader_heard(int descriptor) {
    static uint8_t bytes[512];
    DbusHeader header;
    ssize_t count = recv(descriptor, bytes, sizeof bytes, MSG_DONTWAIT);
    return count > 0 && dbus_size(bytes, (uint32_t)count) == (uint32_t)count && dbus_parse(bytes, (uint32_t)count, &header) &&
           dbus_equal(header.member, "StateChanged");
}

static uint32_t fill_until_half(ctest_t *test, const JuiBytes link, uint32_t serial) {
    int little = 1;
    CHECK(test, setsockopt(portal_descriptor(), SOL_SOCKET, SO_SNDBUF, &little, sizeof little) == 0);
    uint32_t sent = 0;
    while (sent < 64 && step(link)) {
        sent++;
        answer(serial + sent, first_path);
        (void)step(none());
    }
    return sent;
}

static void a_call_written_in_pieces_arrives_whole(ctest_t *test) {
    static Bus reader;
    int pair[2];
    uint32_t serial = 0;
    JuiBytes link = link_of(long_url);
    uint32_t first = waiting_on(test, first_path);
    CHECK(test, socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    bus_init(&reader, NULL, 0);
    reader.socket = pair[0];
    peer.used = 0;
    peer.taken = 0;
    uint32_t whole = fill_until_half(test, link, first);
    CHECK(test, whole < 64);
    CHECK(test, portal_events() == 5);
    screen_reader_says(&reader);
    CHECK(test, reader_heard(pair[1]));
    bool done = false;
    for (uint32_t round = 0; !done && round < 100000; round++) {
        peer_fill(64);
        done = step(link);
        if (!done) {
            screen_reader_says(&reader);
            CHECK(test, reader_heard(pair[1]));
        }
    }
    CHECK(test, done);
    uint32_t calls = 0;
    while (next_call(link, &serial)) {
        calls++;
    }
    CHECK_EQ_U64(test, calls, whole + 1);
    CHECK(test, peer.taken == peer.used);
    CHECK_EQ_U64(test, lines(), 0);
    close(pair[0]);
    close(pair[1]);
}

static JuiBytes text_link(const char *text) {
    return (JuiBytes){(const uint8_t *)text, (uint32_t)strlen(text)};
}

static void non_https_schemes_are_refused_before_any_call(ctest_t *test) {
    static const char *const refused[] = {"http://example.org/", "file:///etc/passwd", "javascript:alert(1)", "mailto:user@example.org",
                                          "httpsx://example.org/", "https://"};
    bus_listen();
    for (uint32_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        CHECK(test, step(text_link(refused[i])));
        CHECK(test, portal_descriptor() < 0);
        CHECK_EQ_U64(test, lines(), i + 1);
    }
    CHECK(test, strstr(said, "example.org") == NULL && strstr(said, "passwd") == NULL && strstr(said, "alert") == NULL);
    JuiBytes upper = text_link("HTTPS://example.org/upper");
    uint32_t serial = 0;
    CHECK(test, open_and_send(upper));
    CHECK(test, next_call(upper, &serial));
    answer(serial, first_path);
    (void)step(none());
    CHECK(test, step(text_link("http://example.org/while-waiting")));
    CHECK(test, !next_call(text_link("http://example.org/while-waiting"), &serial));
    CHECK_EQ_U64(test, lines(), sizeof refused / sizeof refused[0] + 1);
}

CTEST_SUITE("linux_portal", {"links_of_every_length_arrive_whole", links_of_every_length_arrive_whole},
            {"non_https_schemes_are_refused_before_any_call", non_https_schemes_are_refused_before_any_call},
            {"a_dialog_may_take_its_time", a_dialog_may_take_its_time}, {"only_our_response_counts", only_our_response_counts},
            {"a_cancelled_dialog_says_nothing", a_cancelled_dialog_says_nothing}, {"a_second_link_is_sent_at_once", a_second_link_is_sent_at_once},
            {"a_long_message_does_not_swallow_the_response", a_long_message_does_not_swallow_the_response},
            {"a_silent_portal_is_given_up_once", a_silent_portal_is_given_up_once},
            {"two_links_on_a_silent_bus_are_each_given_up", two_links_on_a_silent_bus_are_each_given_up},
            {"two_links_on_a_dying_bus_are_each_given_up", two_links_on_a_dying_bus_are_each_given_up},
            {"a_flood_ends_a_step_and_the_response_is_heard_later", a_flood_ends_a_step_and_the_response_is_heard_later},
            {"reads_are_limited_and_what_was_read_is_all_handled", reads_are_limited_and_what_was_read_is_all_handled},
            {"a_message_that_does_not_parse_does_not_hold_up_the_next", a_message_that_does_not_parse_does_not_hold_up_the_next},
            {"a_silent_bus_drops_the_waiting_link", a_silent_bus_drops_the_waiting_link},
            {"without_a_bus_the_link_is_dropped", without_a_bus_the_link_is_dropped},
            {"a_refusal_leaves_the_connection_usable", a_refusal_leaves_the_connection_usable},
            {"a_bus_that_closes_while_idle_is_opened_again", a_bus_that_closes_while_idle_is_opened_again},
            {"a_call_written_in_pieces_arrives_whole", a_call_written_in_pieces_arrives_whole})
