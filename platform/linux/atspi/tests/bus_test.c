#define _GNU_SOURCE 1

#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/atspi/src/bus.h"
#include "platform/linux/atspi/src/dbus.h"

enum { piece_bytes = 4096, header_bytes = 512, forty_kilobytes = 40960, a_megabyte = 1048576, body_length_at = 4, most_steps = 4096 };

static struct {
    Bus bus;
    int far;
    uint32_t left;
    uint32_t steps;
    uint8_t inbox[bus_inbox_bytes];
} end;

static DbusOut built;
static DbusHeader got;
static uint8_t big[header_bytes];
static const uint8_t zeros[piece_bytes];

static void open_ends(ctest_t *test, uint32_t capacity) {
    int pair[2];
    CHECK(test, socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    bus_init(&end.bus, end.inbox, capacity);
    end.bus.socket = pair[0];
    end.far = pair[1];
    end.left = 0;
    end.steps = 0;
}

static void close_ends(void) {
    bus_close(&end.bus);
    close(end.far);
}

static uint32_t signal_bytes(const char *member) {
    DbusMessage message = {dbus_signal, 1, 0, "/a", "b.c", member, NULL, NULL, NULL};
    dbus_begin(&built, &message);
    (void)dbus_end(&built);
    return built.length;
}

static void start_message(uint32_t total) {
    uint32_t header = signal_bytes("Long");
    uint32_t body = total - header;
    memcpy(big, built.bytes, header);
    memcpy(big + body_length_at, &body, sizeof body);
    (void)send(end.far, big, header, MSG_NOSIGNAL);
    end.left = body;
}

static void feed(void) {
    while (end.left > 0) {
        uint32_t piece = end.left < piece_bytes ? end.left : piece_bytes;
        ssize_t written = send(end.far, zeros, piece, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (written <= 0) {
            return;
        }
        end.left -= (uint32_t)written;
    }
}

static void call_after(void) {
    DbusMessage message = {dbus_call, 7, 0, "/a", "b.c", "Answer", NULL, NULL, NULL};
    dbus_begin(&built, &message);
    (void)dbus_end(&built);
    (void)send(end.far, built.bytes, built.length, MSG_NOSIGNAL);
}

static bool heard(const char *member) {
    bus_new_step(&end.bus);
    end.steps++;
    return bus_receive(&end.bus, &got, false) && dbus_equal(got.member, member);
}

static void skipped_and_answered(ctest_t *test, uint32_t capacity, uint32_t total) {
    bool answered = false;
    bool called = false;
    bool bounded = true;
    open_ends(test, capacity);
    start_message(total);
    while (!answered && end.steps < most_steps) {
        feed();
        if (end.left == 0 && !called) {
            call_after();
            called = true;
        }
        uint32_t before = end.bus.skip;
        answered = heard("Answer");
        bounded = bounded && (before == 0 || before - end.bus.skip <= bus_step_reads * capacity);
    }
    CHECK(test, answered);
    CHECK(test, bounded);
    CHECK(test, end.steps >= total / (bus_step_reads * capacity));
    CHECK(test, end.steps <= total / piece_bytes + total / (bus_step_reads * capacity) + 8);
    CHECK(test, end.bus.socket >= 0);
    close_ends();
}

static void forty_kilobytes_are_skipped(ctest_t *test) {
    skipped_and_answered(test, bus_inbox_bytes, forty_kilobytes);
    skipped_and_answered(test, 1024, forty_kilobytes);
}

static void a_megabyte_in_pieces_is_skipped_step_by_step(ctest_t *test) {
    skipped_and_answered(test, 1024, a_megabyte);
    skipped_and_answered(test, bus_inbox_bytes, a_megabyte);
}

static void a_message_of_the_inbox_size_is_read_and_one_byte_more_is_not(ctest_t *test) {
    open_ends(test, piece_bytes);
    start_message(piece_bytes);
    feed();
    CHECK(test, heard("Long"));
    start_message(piece_bytes + 1);
    feed();
    call_after();
    CHECK(test, heard("Answer"));
    CHECK(test, end.bus.socket >= 0);
    close_ends();
}

static uint32_t stated_size(uint32_t fields, uint32_t body) {
    uint8_t fixed[dbus_fixed_bytes] = {'l', dbus_signal, 0, 1};
    memcpy(fixed + body_length_at, &body, sizeof body);
    memcpy(fixed + 12, &fields, sizeof fields);
    return dbus_size(fixed, sizeof fixed);
}

static void stated_lengths_stop_at_the_most_d_bus_allows(ctest_t *test) {
    CHECK_EQ_U64(test, stated_size(0, dbus_wire_bytes - dbus_fixed_bytes), dbus_wire_bytes);
    CHECK_EQ_U64(test, stated_size(0, dbus_wire_bytes - dbus_fixed_bytes + 1), UINT32_MAX);
    CHECK_EQ_U64(test, stated_size(dbus_wire_array_bytes + 1, 0), UINT32_MAX);
    CHECK_EQ_U64(test, stated_size(UINT32_MAX, UINT32_MAX), UINT32_MAX);
    CHECK_EQ_U64(test, stated_size(0, UINT32_MAX - 8), UINT32_MAX);
    CHECK_EQ_U64(test, stated_size(dbus_wire_array_bytes, dbus_wire_array_bytes), UINT32_MAX);
}

static void the_longest_stated_message_is_skipped_and_one_more_closes(ctest_t *test) {
    open_ends(test, piece_bytes);
    start_message(dbus_wire_bytes);
    CHECK(test, !heard("Long"));
    CHECK(test, end.bus.socket >= 0 && end.bus.skip > 0);
    close_ends();
    open_ends(test, piece_bytes);
    start_message(dbus_wire_bytes + 1);
    CHECK(test, !heard("Long"));
    CHECK(test, end.bus.socket < 0);
    close(end.far);
}

CTEST_SUITE("linux_bus", {"forty_kilobytes_are_skipped", forty_kilobytes_are_skipped},
            {"a_megabyte_in_pieces_is_skipped_step_by_step", a_megabyte_in_pieces_is_skipped_step_by_step},
            {"a_message_of_the_inbox_size_is_read_and_one_byte_more_is_not", a_message_of_the_inbox_size_is_read_and_one_byte_more_is_not},
            {"stated_lengths_stop_at_the_most_d_bus_allows", stated_lengths_stop_at_the_most_d_bus_allows},
            {"the_longest_stated_message_is_skipped_and_one_more_closes", the_longest_stated_message_is_skipped_and_one_more_closes})
