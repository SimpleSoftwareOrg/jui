#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/app/src/replay_read.h"

enum { test_capacity = 64, path_bytes = 64, sentinel_byte = 0xA5 };

static char path[path_bytes];

static bool written(const uint8_t *bytes, uint32_t count) {
    (void)snprintf(path, sizeof path, "replay_read_%d.log", (int)getpid());
    FILE *file = fopen(path, "wb");
    bool whole = file != NULL && (count == 0 || fwrite(bytes, 1, count, file) == count);
    return file != NULL && fclose(file) == 0 && whole;
}

static void fill_pattern(uint8_t *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        bytes[index] = (uint8_t)((index * 37u + 11u) & 0xFFu);
    }
}

static void check_fits(ctest_t *test, uint32_t count) {
    uint8_t expected[test_capacity];
    uint8_t buffer[test_capacity + 1];
    uint32_t length = 999;
    fill_pattern(expected, count);
    memset(buffer, sentinel_byte, sizeof buffer);
    CHECK(test, written(expected, count));
    CHECK(test, replay_read_whole(path, buffer, test_capacity, &length));
    CHECK_EQ_I64(test, remove(path), 0);
    CHECK_EQ_U64(test, length, count);
    if (count > 0) {
        CHECK_EQ_I64(test, memcmp(buffer, expected, count), 0);
    }
    CHECK_EQ_U64(test, buffer[test_capacity], sentinel_byte);
}

static void files_up_to_capacity_are_read_whole(ctest_t *test) {
    check_fits(test, 0);
    check_fits(test, 1);
    check_fits(test, test_capacity - 1);
    check_fits(test, test_capacity);
}

static void file_one_byte_past_capacity_is_refused(ctest_t *test) {
    uint8_t source[test_capacity + 1];
    uint8_t buffer[test_capacity + 1];
    uint32_t length = 0;
    fill_pattern(source, sizeof source);
    memset(buffer, sentinel_byte, sizeof buffer);
    CHECK(test, written(source, sizeof source));
    CHECK(test, !replay_read_whole(path, buffer, test_capacity, &length));
    CHECK_EQ_I64(test, remove(path), 0);
    CHECK_EQ_U64(test, buffer[test_capacity], sentinel_byte);
}

static void missing_file_and_folder_are_refused(ctest_t *test) {
    uint8_t buffer[test_capacity];
    uint32_t length = 999;
    CHECK(test, !replay_read_whole("no such file.log", buffer, test_capacity, &length));
    CHECK(test, !replay_read_whole(".", buffer, test_capacity, &length));
    CHECK(test, !replay_read_whole(NULL, buffer, test_capacity, &length));
}

CTEST_SUITE("linux_replay_read",
            {"files_up_to_capacity_are_read_whole", files_up_to_capacity_are_read_whole},
            {"file_one_byte_past_capacity_is_refused", file_one_byte_past_capacity_is_refused},
            {"missing_file_and_folder_are_refused", missing_file_and_folder_are_refused})
