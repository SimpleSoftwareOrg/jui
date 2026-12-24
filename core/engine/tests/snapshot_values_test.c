#include <stdio.h>
#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    row_values = 3,
    page_rows = (jui_data_node_cap - 2) / row_values,
    never_dropped = jui_replay_ring_bytes / 8 * 7,
    head_length = sizeof(RecordsHeader),
    entry_room = 256
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static _Alignas(8) uint8_t damaged[jui_replay_ring_bytes];
static char path[jui_data_path_bytes];

static JuiReplayEntry values_entry(void) {
    jui_replay_init(&replay, 1);
    (void)jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    uint32_t offset = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    JuiReplayEntry values = entry;
    while (jui_replay_next(log, &offset, &entry) && entry.kind == jui_replay_snapshot) {
        values = entry;
    }
    return values;
}

static bool same_bytes(JuiBytes left, JuiBytes right) {
    return left.length == right.length && (left.length == 0 || memcmp(left.bytes, right.bytes, left.length) == 0);
}

static bool same_node(uint32_t left, uint32_t right) {
    const JuiData *from = &engine.data;
    const JuiData *into = &twin.data;
    JuiNumber number = jui_data_number(from, left);
    JuiNumber other = jui_data_number(into, right);
    bool same = jui_data_kind(from, left) == jui_data_kind(into, right) && jui_data_flag(from, left) == jui_data_flag(into, right);
    same = same && number.mantissa == other.mantissa && number.scale == other.scale;
    same = same && jui_data_declared(from, left) == jui_data_declared(into, right) && from->slot[left] == into->slot[right];
    same = same && same_bytes(jui_data_key(from, left), jui_data_key(into, right));
    return same && same_bytes(jui_data_text(from, left), jui_data_text(into, right));
}

static bool same_tree(uint32_t left, uint32_t right) {
    if (left == jui_data_none || right == jui_data_none) {
        return left == right;
    }
    bool same = same_node(left, right);
    uint32_t first = engine.data.first[left];
    uint32_t second = twin.data.first[right];
    while (same && first != jui_data_none && second != jui_data_none) {
        same = same_tree(first, second);
        first = engine.data.next[first];
        second = twin.data.next[second];
    }
    return same && first == second;
}

static bool comes_back(void) {
    JuiReplayEntry entry = values_entry();
    jui_engine_init(&twin);
    kit_create(&twin);
    bool applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    return applied && same_tree(jui_data_root(&engine.data, kit_surface), jui_data_root(&twin.data, kit_surface));
}

static void start(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
}

static void mixed_page(void) {
    start();
    kit_data_text(&engine, "/form/name", "Zoë / ~1");
    kit_data_text(&engine, "/form/empty", "");
    kit_data_flag(&engine, "/form/yes", 1);
    kit_data_flag(&engine, "/form/no", 0);
    kit_data_container(&engine, "/form/nothing", records_value_null);
    kit_data_container(&engine, "/form/object", records_value_object);
    kit_data_number(&engine, "/amounts/less", -12.25);
    kit_data_number(&engine, "/amounts/zero", 0);
    kit_data_number(&engine, "/amounts/large", 9007199254740991.0);
    kit_data_number(&engine, "/amounts/small", 0.000001);
    kit_data_text(&engine, "/a~1b/c~0d/~01", "escaped");
}

static void every_kind_of_value_comes_back(ctest_t *test) {
    mixed_page();
    CHECK(test, comes_back());
}

static void a_sparse_list_and_its_length_come_back(ctest_t *test) {
    start();
    kit_data_length(&engine, "/rows", 5000);
    kit_data_text(&engine, "/rows/0/name", "first");
    kit_data_text(&engine, "/rows/10/name", "eleventh");
    kit_data_text(&engine, "/rows/4000/name", "far");
    kit_data_container(&engine, "/none", records_value_array);
    CHECK(test, comes_back());
    uint32_t rows = jui_data_find(&twin.data, jui_data_root(&twin.data, kit_surface), (JuiBytes){(const uint8_t *)"/rows", 5});
    CHECK_EQ_U64(test, jui_data_declared(&twin.data, rows), 5000);
}

static void the_deepest_path_comes_back(ctest_t *test) {
    start();
    uint32_t length = 0;
    for (uint32_t i = 0; i < jui_data_segment_cap; i++) {
        length += (uint32_t)snprintf(path + length, sizeof path - length, "/~1~0level");
    }
    CHECK_EQ_U64(test, kit_data_text(&engine, path, "deep"), jui_apply_ok);
    kit_data_text(&engine, "/last", "after the deepest");
    CHECK(test, comes_back());
}

static void full_page(void) {
    start();
    kit_data_container(&engine, "/rows", records_value_array);
    for (uint32_t i = 0; i < page_rows; i++) {
        snprintf(path, sizeof path, "/rows/%u/id", i);
        kit_data_number(&engine, path, 1000 + i);
        snprintf(path, sizeof path, "/rows/%u/name", i);
        kit_data_text(&engine, path, "Item");
    }
}

static void a_page_with_every_value_it_may_have_fits_the_ring(ctest_t *test) {
    full_page();
    CHECK(test, jui_data_nodes_used(&engine.data) + row_values > jui_data_node_cap);
    jui_replay_init(&replay, 1);
    CHECK(test, jui_snapshot_write(&engine, &replay));
    CHECK_EQ_U64(test, replay.header.dropped, 0);
    CHECK(test, replay.snapshot_bytes < never_dropped);
    CHECK(test, comes_back());
}

static JuiSnapshotStatus apply_bytes(uint32_t length) {
    jui_engine_init(&twin);
    kit_create(&twin);
    JuiReplayEntry entry = {jui_replay_snapshot, {damaged, length}};
    return jui_snapshot_apply(&twin, &entry);
}

static void a_cut_entry_is_refused(ctest_t *test) {
    mixed_page();
    JuiReplayEntry entry = values_entry();
    memcpy(damaged, entry.bytes.bytes, entry.bytes.length);
    CHECK_EQ_U64(test, apply_bytes(entry.bytes.length), jui_snapshot_ok);
    uint32_t taken = 0;
    for (uint32_t length = 0; length < entry.bytes.length; length++) {
        taken += apply_bytes(length) == jui_snapshot_ok ? 1 : 0;
    }
    CHECK_EQ_U64(test, taken, 0);
}

static JuiSnapshotStatus apply_values(const uint8_t *bytes, uint32_t count) {
    start();
    JuiReplayEntry entry = values_entry();
    RecordsHeader head;
    memcpy(&head, entry.bytes.bytes, sizeof head);
    head.length = head_length + count;
    memcpy(damaged, &head, sizeof head);
    memcpy(damaged + sizeof head, bytes, count);
    return apply_bytes(head.length);
}

typedef struct {
    uint8_t bytes[16];
    uint32_t count;
} Damage;

static void a_damaged_value_is_refused(ctest_t *test) {
    static const Damage cases[] = {
        {{jui_kind_object, 1, 1, 'a'}, 4},
        {{jui_kind_object, 0, jui_kind_null, 2, 1, 'a'}, 6},
        {{jui_kind_object, 0, jui_kind_null, 0xFF, 1, 'a'}, 6},
        {{jui_kind_absent, 0}, 2},
        {{7, 0}, 2},
        {{jui_kind_string, 0, 9, 'a'}, 4},
        {{jui_kind_number, 0, 1, 19}, 4},
        {{jui_kind_number, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 1, 1}, 14},
        {{jui_kind_array, 0, 0xFF, 0xFF, 0xFF, 0x7F}, 6},
    };
    static const uint8_t fine[] = {jui_kind_object, 0, jui_kind_null, 1, 1, 'a'};
    CHECK_EQ_U64(test, apply_values(fine, sizeof fine), jui_snapshot_ok);
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CHECK_EQ_U64(test, apply_values(cases[i].bytes, cases[i].count), jui_snapshot_malformed);
    }
}

static void a_path_longer_than_any_page_has_is_refused(ctest_t *test) {
    static uint8_t bytes[2 + jui_data_segment_cap * (entry_room + 4)];
    uint32_t used = 2;
    bytes[0] = jui_kind_object;
    for (uint32_t depth = 1; depth <= jui_data_segment_cap; depth++) {
        const uint8_t head[] = {jui_kind_object, (uint8_t)depth, 0x80, 2};
        memcpy(bytes + used, head, sizeof head);
        memset(bytes + used + sizeof head, '/', entry_room);
        used += (uint32_t)sizeof head + entry_room;
    }
    CHECK_EQ_U64(test, apply_values(bytes, used), jui_snapshot_malformed);
}

CTEST_SUITE("snapshot_values",
            { "every_kind_of_value_comes_back", every_kind_of_value_comes_back },
            { "a_sparse_list_and_its_length_come_back", a_sparse_list_and_its_length_come_back },
            { "the_deepest_path_comes_back", the_deepest_path_comes_back },
            { "a_page_with_every_value_it_may_have_fits_the_ring", a_page_with_every_value_it_may_have_fits_the_ring },
            { "a_cut_entry_is_refused", a_cut_entry_is_refused },
            { "a_damaged_value_is_refused", a_damaged_value_is_refused },
            { "a_path_longer_than_any_page_has_is_refused", a_path_longer_than_any_page_has_is_refused })
