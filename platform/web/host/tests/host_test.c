#include "ctest/ctest.h"
#include "platform/web/host/host.h"

static void commands_are_fixed_rows_in_order(ctest_t *test) {
    host_commands_clear();
    CHECK(test, host_cursor(1));
    CHECK(test, host_ime_area(-5, 6, 7, 8));
    CHECK_EQ_U64(test, host_command_count(), 2);
    const uint32_t *rows = host_commands();
    CHECK_EQ_U64(test, rows[0], host_op_cursor);
    CHECK_EQ_U64(test, rows[1], 1);
    CHECK_EQ_U64(test, rows[host_command_words], host_op_ime_area);
    CHECK_EQ_U64(test, rows[host_command_words + 1], (uint32_t)-5);
    CHECK_EQ_U64(test, rows[host_command_words + 4], 8);
}

static void clipboard_carries_requests_and_text(ctest_t *test) {
    host_commands_clear();
    static const uint8_t clip[4] = {'c', 'o', 'p', 'y'};
    CHECK(test, host_clipboard(3, clip, 4));
    const uint32_t *rows = host_commands();
    CHECK_EQ_U64(test, rows[0], host_op_clipboard);
    CHECK_EQ_U64(test, rows[1], 3);
    CHECK_EQ_U64(test, rows[3], 4);
}

static void draw_carries_count_and_clear_colour(ctest_t *test) {
    host_commands_clear();
    static const uint8_t instances[8] = {0};
    CHECK(test, host_draw(instances, 3, 0xff00ff00u));
    const uint32_t *rows = host_commands();
    CHECK_EQ_U64(test, rows[0], host_op_draw);
    CHECK_EQ_U64(test, rows[2], 3);
    CHECK_EQ_U64(test, rows[3], 0xff00ff00u);
}

static void a_draw_part_carries_its_place_in_the_frame(ctest_t *test) {
    host_commands_clear();
    static const uint8_t instances[8] = {0};
    CHECK(test, host_draw_part(instances, 2, 7, 256u | 300u << host_half_bits));
    const uint32_t *rows = host_commands();
    CHECK_EQ_U64(test, rows[0], host_op_draw);
    CHECK_EQ_U64(test, rows[2], 2);
    CHECK_EQ_U64(test, rows[4], 256u | 300u << host_half_bits);
}

static void an_accessibility_update_carries_its_address_and_length(ctest_t *test) {
    host_commands_clear();
    static const uint8_t update[16] = {0};
    CHECK(test, host_a11y(update, sizeof update));
    const uint32_t *rows = host_commands();
    CHECK_EQ_U64(test, rows[0], host_op_a11y);
    CHECK_EQ_U64(test, rows[1], (uint32_t)(uintptr_t)update);
    CHECK_EQ_U64(test, rows[2], sizeof update);
}

static void an_atlas_tile_packs_its_place_and_size(ctest_t *test) {
    host_commands_clear();
    CHECK(test, host_atlas_tile(0, 3u | 4u << host_half_bits, 20u | 30u << host_half_bits));
    const uint32_t *rows = host_commands();
    CHECK_EQ_U64(test, rows[0], host_op_atlas_tile);
    CHECK_EQ_U64(test, rows[2] >> host_half_bits, 4);
    CHECK_EQ_U64(test, rows[3] & 0xffffu, 20);
}

static void a_catalog_request_carries_its_identifier(ctest_t *test) {
    host_commands_clear();
    CHECK(test, host_catalog("jui/chart/v1", 12));
    const uint32_t *rows = host_commands();
    CHECK_EQ_U64(test, rows[0], host_op_catalog);
    CHECK_EQ_U64(test, rows[2], 12);
}

static void a_full_buffer_refuses_and_clears(ctest_t *test) {
    host_commands_clear();
    for (uint32_t index = 0; index < host_command_capacity; index++) {
        CHECK(test, host_cursor(index));
    }
    CHECK(test, !host_cursor(0));
    CHECK_EQ_U64(test, host_command_count(), host_command_capacity);
    host_commands_clear();
    CHECK_EQ_U64(test, host_command_count(), 0);
    CHECK(test, host_log("x", 1));
}

static void an_image_carries_its_url_and_packed_area(ctest_t *test) {
    host_commands_clear();
    CHECK(test, host_atlas_image("a.png", 5, 300u << host_half_bits, 64u | 48u << host_half_bits));
    const uint32_t *rows = host_commands();
    CHECK_EQ_U64(test, rows[0], host_op_atlas_image);
    CHECK_EQ_U64(test, rows[2], 5);
    CHECK_EQ_U64(test, rows[3], 300u << 16);
    CHECK_EQ_U64(test, rows[4], 64u | 48u << 16);
}

CTEST_SUITE("web_host",
            { "an_atlas_tile_packs_its_place_and_size", an_atlas_tile_packs_its_place_and_size },
            { "commands_are_fixed_rows_in_order", commands_are_fixed_rows_in_order },
            { "clipboard_carries_requests_and_text", clipboard_carries_requests_and_text },
            { "draw_carries_count_and_clear_colour", draw_carries_count_and_clear_colour },
            { "a_draw_part_carries_its_place_in_the_frame", a_draw_part_carries_its_place_in_the_frame },
            { "an_accessibility_update_carries_its_address_and_length", an_accessibility_update_carries_its_address_and_length },
            { "a_catalog_request_carries_its_identifier", a_catalog_request_carries_its_identifier },
            { "a_full_buffer_refuses_and_clears", a_full_buffer_refuses_and_clears },
            { "an_image_carries_its_url_and_packed_area", an_image_carries_its_url_and_packed_area })
