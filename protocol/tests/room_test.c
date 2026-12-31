#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

static const char create[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"root\",\"component\":\"Button\"}]}}\n";
static const char update[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"";
static const char refused[] = "\"code\":\"DATA_ERROR\",\"surfaceId\":\"s\",\"path\":\"/value\",\"message\":\"The data models hold at most 2047 values";
static const uint32_t block_head = 8;

static void open_page(void) {
    input_start();
    input_put(create);
}

static void put_list(const char *path, const char *item, uint32_t count) {
    input_put(update);
    input_put(path);
    input_put("\",\"value\":[");
    input_put(item);
    for (uint32_t i = 1; i < count; i++) {
        input_put(",");
        input_put(item);
    }
    input_put("]}}\n");
}

static void put_text(const char *path, uint32_t length) {
    input_put(update);
    input_put(path);
    input_put("\",\"value\":\"");
    input_repeat("x", length);
    input_put("\"}}\n");
}

static uint32_t errors_of(void) {
    harness_open(&protocol, false, NULL, 0);
    harness_reset(&capture);
    harness_run(&protocol, input_text(), 0, &capture);
    return protocol.errors;
}

static uint32_t live_values(void) {
    return protocol.data.live;
}

static const uint32_t half = 1000;
static const uint32_t rest = records_cap_data_node - 3 - 1000;

static void fill_values(const char *item) {
    open_page();
    put_list("/rows", item, half);
    put_list("/more", item, rest);
}

static void the_last_value_fits(ctest_t *test) {
    fill_values("1");
    CHECK_EQ_U64(test, errors_of(), 0);
    CHECK_EQ_U64(test, live_values(), records_cap_data_node);
    put_list("/more", "2", rest);
    put_text("/more/7", 9);
    CHECK_EQ_U64(test, errors_of(), 0);
    put_text("/last", 1);
    CHECK_EQ_U64(test, errors_of(), 1);
    CHECK(test, capture_has(&capture, refused));
    CHECK_EQ_U64(test, live_values(), records_cap_data_node);
}

static void one_value_too_many(ctest_t *test) {
    open_page();
    put_list("/rows", "1", records_cap_data_node - 1);
    CHECK_EQ_U64(test, errors_of(), 1);
    CHECK(test, capture_has(&capture, refused));
    CHECK_EQ_U64(test, live_values(), 1);
}

static void put_far(uint32_t index) {
    input_put(update);
    input_put("/more/");
    input_number(index);
    input_put("\",\"value\":1}}\n");
}

static void padding_counts(ctest_t *test) {
    open_page();
    put_list("/rows", "1", half);
    put_far(rest - 1);
    CHECK_EQ_U64(test, errors_of(), 0);
    CHECK_EQ_U64(test, live_values(), records_cap_data_node);
    put_far(rest);
    CHECK_EQ_U64(test, errors_of(), 1);
}

static void fill_texts(uint32_t last) {
    static const uint32_t text = 8000;
    static const uint32_t texts = 4;
    static const uint32_t key = 4;
    static const char *const paths[] = {"/aaaa", "/bbbb", "/cccc", "/dddd"};
    open_page();
    for (uint32_t i = 0; i < texts; i++) {
        put_text(paths[i], text);
    }
    uint32_t used = texts * (block_head + key + block_head + text) + block_head + key + block_head;
    put_text("/eeee", records_cap_data_bytes - used + last);
}

static void the_last_byte_fits(ctest_t *test) {
    fill_texts(0);
    CHECK_EQ_U64(test, errors_of(), 0);
    fill_texts(1);
    CHECK_EQ_U64(test, errors_of(), 1);
    CHECK(test, capture_has(&capture, refused));
}

static void numbers_take_no_bytes(ctest_t *test) {
    fill_values("1234567890123456");
    CHECK_EQ_U64(test, errors_of(), 0);
}

static void a_text_needs_room_beside_the_old_one(ctest_t *test) {
    fill_texts(0);
    put_text("/aaaa", 4000);
    CHECK_EQ_U64(test, errors_of(), 1);
    put_list("/aaaa", "1", 1);
    put_text("/aaaa", 4000);
    CHECK_EQ_U64(test, errors_of(), 1);
}

static const char *after_refusal(const char *path, uint32_t count, const char *tail) {
    open_page();
    put_list(path, "1", records_cap_data_node);
    input_put(update);
    input_put(tail);
    input_put("}}\n");
    put_list("/later", "2", count);
    errors_of();
    return harness_describe(&capture);
}

static void the_page_is_told(ctest_t *test) {
    static const char told[] = "commit 0\nerror 0 12\n";
    static const char over[] = "error 0 0\n";
    const char *text = after_refusal("/rows", 1, "/status\",\"value\":1");
    CHECK(test, strstr(text, told) != NULL && strstr(text, over) == NULL);
    text = after_refusal("/rows", 1, "/rows/3\",\"value\":1");
    CHECK(test, strstr(text, over) == NULL);
    text = after_refusal("/rows", 1, "/rowsets\",\"value\":1");
    CHECK(test, strstr(text, over) == NULL);
    text = after_refusal("/rows", 1, "/rows\",\"value\":[1]");
    CHECK(test, strstr(text, told) != NULL && strstr(text, over) != NULL);
    text = after_refusal("/rows", 1, "/\",\"value\":{}");
    CHECK(test, strstr(text, over) != NULL);
    text = after_refusal("/", 1, "/rows\",\"value\":[1],\"juiWindow\":{\"length\":9000}");
    CHECK(test, strstr(text, over) != NULL);
    text = after_refusal("/", 1, "/rows\",\"value\":[1]");
    CHECK(test, strstr(text, over) == NULL);
}

static bool every_record_valid(const Capture *source) {
    const uint8_t *bytes = harness_records(source);
    uint32_t offset = 0;
    while (offset < source->records_used) {
        uint32_t length = records_check(bytes + offset, source->records_used - offset);
        if (length == 0) {
            return false;
        }
        offset += length;
    }
    return offset == source->records_used;
}

static uint32_t write_digits(char *out, uint32_t value) {
    char reversed[12];
    uint32_t count = 0;
    do {
        reversed[count++] = "0123456789"[value % 10];
        value /= 10;
    } while (value > 0);
    for (uint32_t i = 0; i < count; i++) {
        out[i] = reversed[count - 1 - i];
    }
    return count;
}

static bool every_item_present(const char *text, uint32_t count) {
    static const char prefix[] = "write 0 '/rows_of_a_list_with_a_long_name_that_each_record_repeats/";
    static const char suffix[] = "/abcdefgh' 1\n";
    char needle[128];
    uint32_t head = sizeof prefix - 1;
    uint32_t tail = sizeof suffix - 1;
    memcpy(needle, prefix, head);
    const char *cursor = text;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t digits = write_digits(needle + head, i);
        memcpy(needle + head + digits, suffix, tail + 1);
        cursor = strstr(cursor, needle);
        if (cursor == NULL) {
            return false;
        }
        cursor += head + digits + tail;
    }
    return true;
}

static void a_message_over_the_old_outbox_limit_arrives_whole(ctest_t *test) {
    open_page();
    put_list("/rows_of_a_list_with_a_long_name_that_each_record_repeats", "{\"abcdefgh\":1}", 700);
    CHECK_EQ_U64(test, errors_of(), 0);
    CHECK(test, capture.records_used > 147456 && capture.records_used <= 212992);
    CHECK(test, every_record_valid(&capture));
    const char *text = harness_describe(&capture);
    CHECK(test, strstr(text, "invalid\n") == NULL);
    CHECK(test, every_item_present(text, 700));
    CHECK(test, strstr(text, "commit 1\n") != NULL);
}

static void a_message_too_long_is_told(ctest_t *test) {
    open_page();
    put_list("/rows_of_a_list_with_a_long_name_that_each_record_repeats", "{\"abcdefgh\":1}", 900);
    CHECK_EQ_U64(test, errors_of(), 1);
    CHECK(test, capture_has(&capture, "\"path\":\"/value\",\"message\":\"One message becomes at most 212992 bytes of records"));
    CHECK(test, strstr(harness_describe(&capture), "commit 0\nerror 0 1\n") != NULL);
}

static void put_exact_property_bytes(uint32_t extra) {
    enum { full_count = 12, full_length = 8000, root_bytes = 36, row_head = 28 };
    open_page();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"x\"}");
    for (uint32_t i = 0; i < full_count; i++) {
        input_put(",{\"id\":\"c");
        input_number(i);
        input_put("\",\"component\":\"Text\",\"text\":\"");
        input_repeat("x", full_length);
        input_put("\"}");
    }
    uint32_t used = root_bytes + full_count * (row_head + full_length);
    uint32_t last_length = records_cap_property_bytes - used - row_head + extra;
    input_put(",{\"id\":\"last\",\"component\":\"Text\",\"text\":\"");
    input_repeat("x", last_length);
    input_put("\"}]}}\n");
}

static void one_byte_over_property_bytes_is_refused(ctest_t *test) {
    put_exact_property_bytes(0);
    CHECK_EQ_U64(test, errors_of(), 0);
    put_exact_property_bytes(1);
    CHECK_EQ_U64(test, errors_of(), 1);
    CHECK(test, capture_has(&capture, "\"path\":\"/components\",\"message\":\"All surfaces together hold at most 98304 bytes of component properties"));
}

static void put_components(uint32_t count, bool late) {
    input_put("{\"version\":\"1.0\",\"updateComponents\":{");
    input_put(late ? "" : "\"surfaceId\":\"s\",");
    input_put("\"components\":[{\"id\":\"root\",\"component\":\"T\"}");
    for (uint32_t i = 1; i < count; i++) {
        input_put(",{\"id\":\"c");
        input_number(i);
        input_put("\",\"component\":\"T\"}");
    }
    input_put(late ? "],\"surfaceId\":\"s\"}}\n" : "]}}\n");
}

static void components_sent_again_count_once(ctest_t *test) {
    for (uint32_t late = 0; late < 2; late++) {
        open_page();
        put_components(records_cap_component_row, late == 1);
        put_components(records_cap_component_row, late == 1);
        CHECK_EQ_U64(test, errors_of(), 0);
        put_components(records_cap_component_row + 1, late == 1);
        CHECK_EQ_U64(test, errors_of(), 1);
        CHECK(test, capture_has(&capture, "\"path\":\"/components\",\"message\":\"All surfaces together hold at most 640 components"));
        CHECK(test, strstr(harness_describe(&capture), "error 0 1\n") != NULL);
        put_components(1, late == 1);
        CHECK_EQ_U64(test, errors_of(), 1);
        CHECK(test, strstr(harness_describe(&capture), "error 0 0\n") != NULL);
    }
}

static void a_deleted_page_forgets(ctest_t *test) {
    open_page();
    put_list("/rows", "1", records_cap_data_node);
    input_put("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n");
    input_put(create);
    put_list("/rows", "1", 1);
    CHECK_EQ_U64(test, errors_of(), 1);
    CHECK(test, strstr(harness_describe(&capture), "error 0 0\n") == NULL);
}

static void nothing_left_counts_nothing(ctest_t *test) {
    open_page();
    put_list("/rows", "{\"key\":\"text\",\"key\":\"again\",\"number\":12}", 200);
    put_text("/rows", 300);
    put_text("/rows/key", 3);
    put_list("/rows", "\"text\"", 40);
    put_text("/rows/3", 7);
    put_text("/rows/90", 5);
    put_list("/more", "1", records_cap_data_node);
    CHECK_EQ_U64(test, errors_of(), 2);
    CHECK(test, protocol.data.room_bytes > 0);
    input_put("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n");
    CHECK_EQ_U64(test, errors_of(), 2);
    CHECK_EQ_U64(test, live_values(), 0);
    CHECK_EQ_U64(test, protocol.data.room_bytes, 0);
}

CTEST_SUITE("room",
            {"the_last_value_fits", the_last_value_fits},
            {"one_value_too_many", one_value_too_many},
            {"padding_counts", padding_counts},
            {"the_last_byte_fits", the_last_byte_fits},
            {"numbers_take_no_bytes", numbers_take_no_bytes},
            {"a_text_needs_room_beside_the_old_one", a_text_needs_room_beside_the_old_one},
            {"the_page_is_told", the_page_is_told},
            {"a_message_over_the_old_outbox_limit_arrives_whole", a_message_over_the_old_outbox_limit_arrives_whole},
            {"a_message_too_long_is_told", a_message_too_long_is_told},
            {"one_byte_over_property_bytes_is_refused", one_byte_over_property_bytes_is_refused},
            {"components_sent_again_count_once", components_sent_again_count_once},
            {"a_deleted_page_forgets", a_deleted_page_forgets},
            {"nothing_left_counts_nothing", nothing_left_counts_nothing})
