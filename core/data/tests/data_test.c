#include <string.h>

#include "ctest/ctest.h"
#include "core/data/data.h"

static JuiData data;
static uint8_t encoded[8192];
static uint32_t encoded_length;

static JuiBytes text(const char *value) {
    JuiBytes bytes = {(const uint8_t *)value, (uint32_t)strlen(value)};
    return bytes;
}

static void emit(const void *bytes, uint32_t length) {
    memcpy(encoded + encoded_length, bytes, length);
    encoded_length += length;
}

static void emit_tag(char tag) {
    emit(&tag, 1);
}

static void emit_word(uint32_t word) {
    emit(&word, 4);
}

static void emit_string(const char *value) {
    emit_tag('s');
    emit_word((uint32_t)strlen(value));
    emit(value, (uint32_t)strlen(value));
}

static void emit_key(const char *value) {
    emit_tag('k');
    emit_word((uint32_t)strlen(value));
    emit(value, (uint32_t)strlen(value));
}

static void emit_number(int64_t mantissa, uint8_t scale) {
    emit_tag('n');
    emit(&mantissa, 8);
    emit(&scale, 1);
}

static JuiBytes take(void) {
    JuiBytes bytes = {encoded, encoded_length};
    encoded_length = 0;
    return bytes;
}

static JuiBytes string_value(const char *value) {
    emit_string(value);
    return take();
}

static JuiBytes number_value(int64_t mantissa) {
    emit_number(mantissa, 0);
    return take();
}

static void setup(void) {
    jui_data_init(&data);
    encoded_length = 0;
    jui_data_open(&data, 0);
    emit_tag('o');
    emit_word(2);
    emit_key("user");
    emit_tag('o');
    emit_word(2);
    emit_key("name");
    emit_string("Alice");
    emit_key("settings");
    emit_tag('o');
    emit_word(1);
    emit_key("theme");
    emit_string("dark");
    emit_key("items");
    emit_tag('a');
    emit_word(3);
    emit_string("a");
    emit_string("b");
    emit_string("c");
    jui_data_set(&data, 0, text("/"), take());
}

static uint32_t find(const char *path) {
    return jui_data_find(&data, jui_data_root(&data, 0), text(path));
}

static int text_at(const char *path, const char *expected) {
    JuiBytes value = jui_data_text(&data, find(path));
    return value.length == strlen(expected) && memcmp(value.bytes, expected, value.length) == 0;
}

static void empty_model_is_object(ctest_t *test) {
    jui_data_init(&data);
    CHECK_EQ_U64(test, jui_data_open(&data, 1), jui_data_ok);
    CHECK_EQ_U64(test, jui_data_kind(&data, jui_data_root(&data, 1)), jui_kind_object);
    CHECK_EQ_U64(test, jui_data_count(&data, jui_data_root(&data, 1)), 0);
}

static void nested_paths_resolve(ctest_t *test) {
    setup();
    CHECK(test, text_at("/user/name", "Alice"));
    CHECK(test, text_at("/user/settings/theme", "dark"));
    CHECK(test, text_at("/items/1", "b"));
    CHECK_EQ_U64(test, jui_data_count(&data, find("/items")), 3);
    CHECK_EQ_U64(test, find("/"), jui_data_root(&data, 0));
}

static void missing_paths_are_absent(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, find("/nope"), jui_data_none);
    CHECK_EQ_U64(test, find("/user/name/deeper"), jui_data_none);
    CHECK_EQ_U64(test, find("/items/3"), jui_data_none);
    CHECK_EQ_U64(test, find("/items/x"), jui_data_none);
    CHECK_EQ_U64(test, find("/items/01"), jui_data_none);
}

static void set_replaces_and_adds(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/user/name"), string_value("Bob")), jui_data_ok);
    CHECK(test, text_at("/user/name", "Bob"));
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/user/age"), number_value(42)), jui_data_ok);
    CHECK_EQ_U64(test, jui_data_number(&data, find("/user/age")).mantissa, 42);
    CHECK_EQ_U64(test, jui_data_count(&data, find("/user")), 3);
}

static void same_value_is_unchanged(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/user/name"), string_value("Alice")), jui_data_unchanged);
}

static void vivifies_lists_and_objects(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/a/b/0/c"), number_value(123)), jui_data_ok);
    CHECK_EQ_U64(test, jui_data_kind(&data, find("/a/b")), jui_kind_array);
    CHECK_EQ_U64(test, jui_data_kind(&data, find("/a/b/0")), jui_kind_object);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/nested/0/0"), string_value("inner")), jui_data_ok);
    CHECK_EQ_U64(test, jui_data_kind(&data, find("/nested/0")), jui_kind_array);
    CHECK(test, text_at("/nested/0/0", "inner"));
}

static void sparse_list_pads_with_absent(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/data/lists/1/value"), number_value(42)), jui_data_ok);
    CHECK_EQ_U64(test, find("/data/lists/0"), jui_data_none);
    CHECK_EQ_U64(test, jui_data_count(&data, find("/data/lists")), 2);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/items/10000"), string_value("max")), jui_data_ok);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/items/10001"), string_value("x")), jui_data_invalid);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/items/01"), string_value("x")), jui_data_invalid);
}

static void delete_removes_key(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/user/settings/theme"), take()), jui_data_ok);
    CHECK_EQ_U64(test, find("/user/settings/theme"), jui_data_none);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/items/10"), take()), jui_data_unchanged);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/no/such/deep"), take()), jui_data_unchanged);
    CHECK_EQ_U64(test, find("/no"), jui_data_none);
}

static void write_through_primitive_fails(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/user/name/first"), string_value("x")), jui_data_invalid);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/items/name"), string_value("x")), jui_data_invalid);
    CHECK(test, text_at("/user/name", "Alice"));
}

static void escapes_and_slashes(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/a~1b/c~0d/~01"), string_value("v")), jui_data_ok);
    CHECK(test, text_at("/a~1b/c~0d/~01", "v"));
    CHECK_EQ_U64(test, jui_data_count(&data, find("/a~1b")), 1);
    CHECK(test, text_at("//user///name/", "Alice"));
}

static void forbidden_segments_fail(ctest_t *test) {
    setup();
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/__proto__/x"), string_value("v")), jui_data_invalid);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/user/constructor"), string_value("v")), jui_data_invalid);
    CHECK_EQ_U64(test, find("/user/prototype"), jui_data_none);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/toString"), string_value("v")), jui_data_ok);
}

static void root_replacement_and_relative(ctest_t *test) {
    setup();
    uint32_t user = find("/user");
    CHECK(test, jui_data_find(&data, user, text("name")) == find("/user/name"));
    CHECK(test, jui_data_find(&data, user, text("/items/0")) == find("/items/0"));
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text(""), string_value("primitive")), jui_data_ok);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/x"), string_value("v")), jui_data_invalid);
    CHECK_EQ_U64(test, jui_data_nodes_used(&data), 1);
}

static void null_slot_becomes_container(ctest_t *test) {
    setup();
    emit_tag('z');
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/slot"), take()), jui_data_ok);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/slot/inner"), string_value("v")), jui_data_ok);
    CHECK(test, text_at("/slot/inner", "v"));
}

static void node_cap_refuses_and_keeps_model(ctest_t *test) {
    setup();
    uint32_t before = jui_data_nodes_used(&data);
    emit_tag('a');
    emit_word(jui_data_node_cap);
    for (uint32_t i = 0; i < jui_data_node_cap; i++) {
        emit_tag('z');
    }
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/big"), take()), jui_data_full);
    CHECK_EQ_U64(test, jui_data_nodes_used(&data), before);
    CHECK(test, text_at("/user/name", "Alice"));
}

static void bad_encoding_is_invalid(ctest_t *test) {
    setup();
    emit_tag('q');
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/x"), take()), jui_data_invalid);
    emit_tag('s');
    emit_word(99);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/x"), take()), jui_data_invalid);
    emit_number(5, 19);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/x"), take()), jui_data_invalid);
}

static void close_frees_everything(ctest_t *test) {
    setup();
    jui_data_close(&data, 0);
    CHECK_EQ_U64(test, jui_data_nodes_used(&data), 0);
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/x"), string_value("v")), jui_data_invalid);
}

static void long_session_reuses_arena(ctest_t *test) {
    setup();
    char value[64];
    for (uint32_t round = 0; round < 5000; round++) {
        memset(value, 'a' + (int)(round % 26), sizeof value - 1);
        value[sizeof value - 1] = 0;
        jui_data_set(&data, 0, text("/user/name"), string_value(value));
    }
    CHECK_EQ_U64(test, jui_data_text(&data, find("/user/name")).length, 63);
    CHECK(test, text_at("/items/2", "c"));
}

static void related_paths(ctest_t *test) {
    CHECK(test, jui_data_paths_related(text("/user/name"), text("/user")));
    CHECK(test, jui_data_paths_related(text("/user"), text("//user/name/")));
    CHECK(test, jui_data_paths_related(text("/"), text("/anything")));
    CHECK(test, !jui_data_paths_related(text("/user/name"), text("/user/names")));
    CHECK(test, !jui_data_paths_related(text("/items/1"), text("/items/10")));
}

static int converts(double value, int64_t mantissa, uint32_t scale) {
    JuiNumber number = {0, 0};
    return jui_number_from_double(value, &number) && number.mantissa == mantissa && number.scale == scale &&
           jui_number_to_double(number) == value;
}

static void doubles_convert(ctest_t *test) {
    JuiNumber number = {0, 0};
    CHECK(test, converts(12.5, 125, 1));
    CHECK(test, converts(0.1, 1, 1));
    CHECK(test, converts(-3, -3, 0));
    CHECK(test, converts(0, 0, 0));
    CHECK(test, converts(1234567.25, 123456725, 2));
    CHECK(test, !jui_number_from_double(1e20, &number));
    CHECK(test, jui_number_from_double(0.1 + 0.2, &number) && number.mantissa == 3 && number.scale == 1);
}

static int pointer_is(const char *path, const char *expected, uint32_t capacity) {
    static uint8_t out[64];
    uint32_t length = capacity;
    bool fits = jui_data_pointer(&data, find(path), out, &length);
    return fits && length == strlen(expected) && memcmp(out, expected, length) == 0;
}

static void nodes_know_their_pointer(ctest_t *test) {
    setup();
    CHECK(test, pointer_is("/items/2", "/items/2", 64));
    CHECK(test, pointer_is("/user/settings/theme", "/user/settings/theme", 64));
    CHECK(test, pointer_is("/", "", 64));
    CHECK_EQ_U64(test, jui_data_set(&data, 0, text("/a~1b/~0"), number_value(1)), jui_data_ok);
    CHECK(test, pointer_is("/a~1b/~0", "/a~1b/~0", 64));
    CHECK(test, !pointer_is("/user/settings/theme", "/user/settings/theme", 8));
}

CTEST_SUITE("data",
            { "nodes_know_their_pointer", nodes_know_their_pointer },
            { "doubles_convert", doubles_convert },
            { "related_paths", related_paths },
            { "empty_model_is_object", empty_model_is_object },
            { "nested_paths_resolve", nested_paths_resolve },
            { "missing_paths_are_absent", missing_paths_are_absent },
            { "set_replaces_and_adds", set_replaces_and_adds },
            { "same_value_is_unchanged", same_value_is_unchanged },
            { "vivifies_lists_and_objects", vivifies_lists_and_objects },
            { "sparse_list_pads_with_absent", sparse_list_pads_with_absent },
            { "delete_removes_key", delete_removes_key },
            { "write_through_primitive_fails", write_through_primitive_fails },
            { "escapes_and_slashes", escapes_and_slashes },
            { "forbidden_segments_fail", forbidden_segments_fail },
            { "root_replacement_and_relative", root_replacement_and_relative },
            { "null_slot_becomes_container", null_slot_becomes_container },
            { "node_cap_refuses_and_keeps_model", node_cap_refuses_and_keeps_model },
            { "bad_encoding_is_invalid", bad_encoding_is_invalid },
            { "close_frees_everything", close_frees_everything },
            { "long_session_reuses_arena", long_session_reuses_arena })
