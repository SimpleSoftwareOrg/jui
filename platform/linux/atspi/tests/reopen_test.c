#define _GNU_SOURCE 1

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "core/sdk/sdk.h"
#include "ctest/ctest.h"
#include "platform/linux/atspi/atspi.h"
#include "platform/linux/atspi/src/dbus.h"

enum { peer_bytes = 65536, address_bytes = 128, raw_words = 13, second_micros = 1000000, a_minute = 60 };

static struct {
    int listener;
    int peer;
    uint32_t used;
    uint32_t taken;
    uint32_t serial;
    uint8_t inbox[peer_bytes];
} peer;

static DbusOut reply;
static DbusOut asked;
static DbusHeader got;
static AccessTree tree;
static char address[address_bytes];
static char name[address_bytes];
static uint64_t now;

static void add_button(void) {
    uint32_t words[raw_words] = {1, 11, 0, 11, sdk_role_button, sdk_a11y_focusable | sdk_a11y_focused, 10, 20, 100, 40, 0, 0, 0};
    access_reset(&tree);
    (void)access_apply(&tree, (const uint8_t *)words, (uint32_t)sizeof words);
}

static void listen_again(void) {
    struct sockaddr_un place = {.sun_family = AF_UNIX};
    size_t length = strlen(name);
    memcpy(place.sun_path + 1, name, length);
    peer.listener = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    (void)bind(peer.listener, (struct sockaddr *)&place, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + length));
    (void)listen(peer.listener, 4);
}

static void start(void) {
    static uint32_t round;
    if (peer.listener > 0) {
        close(peer.listener);
        close(peer.peer);
    }
    (void)snprintf(name, sizeof name, "jui-reopen-test-%d-%u", (int)getpid(), ++round);
    (void)snprintf(address, sizeof address, "unix:abstract=%s", name);
    peer.peer = -1;
    peer.serial = 0;
    listen_again();
    add_button();
    now = 1;
    atspi_watch(address);
}

static void step(void) {
    AtspiPlace place = {0, 0, 120, "test"};
    atspi_reopen(now);
    (void)atspi_step(&tree, place, true);
}

static bool take_connection(void) {
    int taken = accept4(peer.listener, NULL, NULL, SOCK_CLOEXEC);
    if (taken < 0) {
        return false;
    }
    close(peer.peer);
    peer.peer = taken;
    peer.used = 0;
    peer.taken = 0;
    return true;
}

static void fill(void) {
    ssize_t count = recv(peer.peer, peer.inbox + peer.used, peer_bytes - peer.used, MSG_DONTWAIT);
    peer.used += count > 0 ? (uint32_t)count : 0u;
}

static void skip_line(void) {
    uint8_t *end = memchr(peer.inbox + peer.taken, '\n', peer.used - peer.taken);
    peer.taken = end != NULL ? (uint32_t)(end + 1 - peer.inbox) : peer.taken;
}

static const uint8_t *next(void) {
    fill();
    const uint8_t *spot = peer.inbox + peer.taken;
    uint32_t size = dbus_size(spot, peer.used - peer.taken);
    if (size == 0 || size == UINT32_MAX || size > peer.used - peer.taken || !dbus_parse(spot, size, &got)) {
        return NULL;
    }
    peer.taken += size;
    return spot;
}

static void answer_with(const char *text) {
    DbusMessage message = {dbus_return, ++peer.serial, got.serial, NULL, NULL, NULL, NULL, NULL, "s"};
    dbus_begin(&reply, &message);
    dbus_text(&reply, text);
    (void)dbus_end(&reply);
    (void)send(peer.peer, reply.bytes, reply.length, MSG_NOSIGNAL);
}

static bool greet(ctest_t *test) {
    if (!take_connection()) {
        return false;
    }
    fill();
    CHECK(test, peer.used > 0 && peer.inbox[0] == 0);
    peer.taken = 1;
    skip_line();
    (void)send(peer.peer, "OK 0\r\n", 6, MSG_NOSIGNAL);
    step();
    fill();
    skip_line();
    CHECK(test, next() != NULL && dbus_equal(got.member, "Hello"));
    answer_with(":1.9");
    step();
    return true;
}

static void open_all_the_way(ctest_t *test) {
    step();
    CHECK(test, greet(test));
    CHECK(test, next() != NULL && dbus_equal(got.member, "GetAddress"));
    answer_with(address);
    step();
    CHECK(test, greet(test));
    CHECK(test, atspi_deadline() == 0 && atspi_descriptor() >= 0);
}

static void all_is_announced(ctest_t *test) {
    bool embedded = false;
    bool activated = false;
    bool child = false;
    bool focused = false;
    for (const uint8_t *message = next(); message != NULL; message = next()) {
        embedded = embedded || dbus_equal(got.member, "Embed");
        activated = activated || dbus_equal(got.member, "Activate");
        child = child || dbus_equal(got.member, "ChildrenChanged");
        focused = focused || dbus_equal(got.member, "StateChanged");
    }
    CHECK(test, embedded && activated && child && focused);
}

static void lose_the_bus(void) {
    close(peer.peer);
    peer.peer = -1;
    step();
}

static void everything_is_announced_again(ctest_t *test) {
    start();
    open_all_the_way(test);
    all_is_announced(test);
    step();
    CHECK(test, next() == NULL);
    now += atspi_retry_micros;
    lose_the_bus();
    open_all_the_way(test);
    all_is_announced(test);
}

static void nothing_of_the_old_connection_reaches_the_new(ctest_t *test) {
    start();
    open_all_the_way(test);
    DbusMessage message = {dbus_call, 40, 0, "/org/a11y/atspi/accessible/11", "org.a11y.atspi.Accessible", "GetRole", NULL, NULL, NULL};
    dbus_begin(&asked, &message);
    (void)dbus_end(&asked);
    (void)send(peer.peer, asked.bytes, asked.length / 2, MSG_NOSIGNAL);
    step();
    now += atspi_retry_micros;
    lose_the_bus();
    open_all_the_way(test);
    bool answered = false;
    for (const uint8_t *seen = next(); seen != NULL; seen = next()) {
        answered = answered || got.kind == dbus_return || got.kind == dbus_error;
    }
    CHECK(test, !answered && peer.taken == peer.used);
    (void)send(peer.peer, asked.bytes, asked.length, MSG_NOSIGNAL);
    step();
    CHECK(test, next() != NULL && got.kind == dbus_return && got.reply_serial == 40);
}

static void a_dead_bus_is_tried_once_in_ten_seconds(ctest_t *test) {
    uint32_t tries = 0;
    start();
    CHECK(test, atspi_deadline() == 1);
    for (uint32_t second = 0; second < a_minute; second++) {
        step();
        while (take_connection()) {
            tries++;
            close(peer.peer);
            peer.peer = -1;
        }
        step();
        CHECK(test, atspi_deadline() != 0);
        now += second_micros;
    }
    CHECK_EQ_U64(test, tries, 6);
}

static void a_bus_that_comes_back_is_opened(ctest_t *test) {
    start();
    close(peer.listener);
    step();
    CHECK(test, atspi_descriptor() < 0 && atspi_deadline() == 1 + atspi_retry_micros);
    listen_again();
    now += atspi_retry_micros - 1;
    step();
    CHECK(test, !take_connection());
    now += 1;
    open_all_the_way(test);
}

static bool closed_by_the_window(void) {
    uint8_t byte = 0;
    ssize_t count = 1;
    while (count > 0) {
        count = recv(peer.peer, &byte, sizeof byte, MSG_DONTWAIT);
    }
    return count == 0;
}

static void stalled_until_the_next_try(ctest_t *test) {
    uint64_t due = atspi_deadline();
    for (uint32_t index = 0; index < 3; index++) {
        step();
    }
    CHECK(test, atspi_deadline() == due && !take_connection() && !closed_by_the_window());
    now = due;
    step();
    CHECK(test, closed_by_the_window());
    CHECK(test, take_connection());
    CHECK(test, !take_connection());
}

static void a_bus_that_accepts_and_says_nothing_is_given_up(ctest_t *test) {
    start();
    step();
    CHECK(test, take_connection());
    stalled_until_the_next_try(test);
}

static void a_bus_that_never_tells_the_address_is_given_up(ctest_t *test) {
    start();
    step();
    CHECK(test, greet(test));
    CHECK(test, next() != NULL && dbus_equal(got.member, "GetAddress"));
    stalled_until_the_next_try(test);
}

static void the_healthy_bridge_asks_for_no_wake(ctest_t *test) {
    start();
    open_all_the_way(test);
    CHECK(test, atspi_deadline() == 0);
    atspi_close();
    CHECK(test, atspi_deadline() == 0 && atspi_descriptor() < 0);
}

static void apply_button(const char *label, const char *description) {
    enum { raw_text = 64 };
    _Alignas(4) uint8_t raw[raw_words * 4 + raw_text];
    uint32_t label_length = (uint32_t)strlen(label);
    uint32_t description_length = (uint32_t)strlen(description);
    uint32_t words[raw_words] = {1, 11, 0, 11, sdk_role_button, sdk_a11y_focusable | sdk_a11y_focused, 10, 20, 100, 40, label_length, 0,
                                 description_length};
    memset(raw, 0, sizeof raw);
    memcpy(raw, words, sizeof words);
    memcpy(raw + sizeof words, label, label_length);
    memcpy(raw + sizeof words + label_length, description, description_length);
    (void)access_apply(&tree, raw, (uint32_t)sizeof words + (label_length + description_length + 3u) / 4u * 4u);
}

static void read_property_changes(ctest_t *test, uint32_t *name_count, uint32_t *desc_count, const char *expected_text) {
    *name_count = 0;
    *desc_count = 0;
    for (const uint8_t *message = next(); message != NULL; message = next()) {
        if (!dbus_equal(got.member, "PropertyChange")) {
            continue;
        }
        DbusIn reader = dbus_body(message, &got);
        DbusText detail = dbus_in_text(&reader);
        (void)dbus_in_u32(&reader);
        (void)dbus_in_u32(&reader);
        if (reader.bad || reader.offset >= reader.length) {
            CHECK(test, false);
            continue;
        }
        uint32_t sig_length = reader.bytes[reader.offset];
        reader.offset += 2u + sig_length;
        if (reader.offset > reader.length) {
            CHECK(test, false);
            continue;
        }
        DbusText value = dbus_in_text(&reader);
        CHECK(test, !reader.bad);
        if (dbus_equal(detail, "accessible-name")) {
            (*name_count)++;
            if (expected_text != NULL) {
                CHECK(test, dbus_equal(value, expected_text));
            }
        } else if (dbus_equal(detail, "accessible-description")) {
            (*desc_count)++;
            if (expected_text != NULL) {
                CHECK(test, dbus_equal(value, expected_text));
            }
        }
    }
}

static void description_change_is_told_once(ctest_t *test) {
    uint32_t name_count = 0;
    uint32_t desc_count = 0;
    start();
    apply_button("Inbox", "");
    open_all_the_way(test);
    all_is_announced(test);
    apply_button("Inbox", "3 unread");
    step();
    read_property_changes(test, &name_count, &desc_count, "3 unread");
    CHECK_EQ_U64(test, name_count, 0);
    CHECK_EQ_U64(test, desc_count, 1);
    apply_button("Inbox", "3 unread");
    step();
    read_property_changes(test, &name_count, &desc_count, NULL);
    CHECK_EQ_U64(test, name_count, 0);
    CHECK_EQ_U64(test, desc_count, 0);
    apply_button("Inbox", "");
    step();
    read_property_changes(test, &name_count, &desc_count, "");
    CHECK_EQ_U64(test, name_count, 0);
    CHECK_EQ_U64(test, desc_count, 1);
    apply_button("Mail", "");
    step();
    read_property_changes(test, &name_count, &desc_count, "Mail");
    CHECK_EQ_U64(test, name_count, 1);
    CHECK_EQ_U64(test, desc_count, 0);
}

CTEST_SUITE("linux_reopen", {"everything_is_announced_again", everything_is_announced_again},
            {"nothing_of_the_old_connection_reaches_the_new", nothing_of_the_old_connection_reaches_the_new},
            {"a_dead_bus_is_tried_once_in_ten_seconds", a_dead_bus_is_tried_once_in_ten_seconds},
            {"a_bus_that_comes_back_is_opened", a_bus_that_comes_back_is_opened},
            {"a_bus_that_accepts_and_says_nothing_is_given_up", a_bus_that_accepts_and_says_nothing_is_given_up},
            {"a_bus_that_never_tells_the_address_is_given_up", a_bus_that_never_tells_the_address_is_given_up},
            {"the_healthy_bridge_asks_for_no_wake", the_healthy_bridge_asks_for_no_wake},
            {"description_change_is_told_once", description_change_is_told_once})
