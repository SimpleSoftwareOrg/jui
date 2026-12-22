#include <string.h>

#include "ctest/ctest.h"
#include "core/arena/arena.h"

enum { test_capacity = 64, test_handles = 4 };

static uint8_t test_bytes[test_capacity];
static uint32_t test_offsets[test_handles];
static JuiArena arena;

static void fresh(void) {
    JuiArenaStorage storage = {test_bytes, test_capacity, test_offsets, test_handles};
    jui_arena_init(&arena, storage);
}

static void put(uint32_t handle, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    uint8_t *payload = jui_arena_reserve(&arena, handle, length);
    if (payload != 0) {
        memcpy(payload, text, length);
    }
}

static int same(uint32_t handle, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    return jui_arena_length(&arena, handle) == length && memcmp(jui_arena_payload(&arena, handle), text, length) == 0;
}

static void put_and_read_back(ctest_t *test) {
    fresh();
    put(0, "hello");
    put(1, "world!");
    CHECK(test, same(0, "hello"));
    CHECK(test, same(1, "world!"));
    CHECK_EQ_U64(test, jui_arena_used(&arena), 32);
}

static void replace_frees_old_block_on_compaction(ctest_t *test) {
    fresh();
    for (uint32_t round = 0; round < 50; round++) {
        put(round % 2, round % 3 == 0 ? "abcdefghijkl" : "xy");
        put(2, "keep");
    }
    CHECK(test, same(2, "keep"));
    CHECK(test, jui_arena_used(&arena) <= test_capacity);
}

static void full_arena_refuses(ctest_t *test) {
    fresh();
    put(0, "0123456789012345678901234567890123456789012345");
    CHECK(test, jui_arena_reserve(&arena, 1, 20) == 0);
    CHECK(test, same(0, "0123456789012345678901234567890123456789012345"));
    jui_arena_drop(&arena, 0);
    CHECK(test, jui_arena_reserve(&arena, 1, 20) != 0);
}

static void bad_handle_refuses(ctest_t *test) {
    fresh();
    CHECK(test, jui_arena_reserve(&arena, test_handles, 1) == 0);
    CHECK(test, jui_arena_payload(&arena, 3) == 0);
    CHECK_EQ_U64(test, jui_arena_length(&arena, 9), 0);
}

static void empty_payload_is_live(ctest_t *test) {
    fresh();
    CHECK(test, jui_arena_reserve(&arena, 3, 0) != 0);
    CHECK(test, jui_arena_payload(&arena, 3) != 0);
    CHECK_EQ_U64(test, jui_arena_length(&arena, 3), 0);
}

static void move_transfers_block(ctest_t *test) {
    fresh();
    put(0, "moved");
    put(1, "abcdefghijklmnopqrstuvwxyz");
    jui_arena_move(&arena, 0, 2);
    CHECK(test, jui_arena_payload(&arena, 0) == 0);
    CHECK(test, same(2, "moved"));
    jui_arena_drop(&arena, 1);
    put(3, "0123456789012345678901234567890");
    CHECK(test, same(2, "moved"));
    CHECK(test, same(3, "0123456789012345678901234567890"));
}

static void fits_checks_new_blocks_and_overflow(ctest_t *test) {
    fresh();
    JuiArenaResize none = {jui_arena_none, 0};
    CHECK(test, jui_arena_fits(&arena, 4, 8, none));
    CHECK(test, !jui_arena_fits(&arena, 5, 8, none));
    CHECK(test, jui_arena_fits(&arena, 1, 56, none));
    CHECK(test, !jui_arena_fits(&arena, 1, 57, none));
    CHECK(test, !jui_arena_fits(&arena, UINT32_MAX, 0, none));
    CHECK(test, !jui_arena_fits(&arena, 1, UINT32_MAX, none));
}

static void fits_checks_resize_boundaries(ctest_t *test) {
    fresh();
    put(0, "12345678");
    put(1, "abcdefgh");
    CHECK_EQ_U64(test, jui_arena_used(&arena), 32);
    JuiArenaResize grow_fit = {0, 28};
    JuiArenaResize grow_full = {0, 29};
    CHECK(test, jui_arena_fits(&arena, 1, 4, grow_fit));
    CHECK(test, !jui_arena_fits(&arena, 1, 4, grow_full));
    JuiArenaResize fresh_handle = {2, 24};
    CHECK(test, jui_arena_fits(&arena, 0, 0, fresh_handle));
    CHECK(test, !jui_arena_fits(&arena, 1, 0, fresh_handle));
    JuiArenaResize shrink = {0, 0};
    CHECK(test, jui_arena_fits(&arena, 3, 4, shrink));
    CHECK(test, !jui_arena_fits(&arena, 4, 4, shrink));
}

CTEST_SUITE("arena",
            { "move_transfers_block", move_transfers_block },
            { "put_and_read_back", put_and_read_back },
            { "replace_frees_old_block_on_compaction", replace_frees_old_block_on_compaction },
            { "full_arena_refuses", full_arena_refuses },
            { "bad_handle_refuses", bad_handle_refuses },
            { "empty_payload_is_live", empty_payload_is_live },
            { "fits_checks_new_blocks_and_overflow", fits_checks_new_blocks_and_overflow },
            { "fits_checks_resize_boundaries", fits_checks_resize_boundaries })
