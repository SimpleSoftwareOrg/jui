#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

static void run(bool strict, const char *input, Capture *into) {
    harness_open(&protocol, strict, NULL, 0);
    harness_reset(into);
    harness_run(&protocol, input, 0, into);
}

static void start_built(void) {
    input_start();
    input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\"}}\n");
}

static void expect_refusal(ctest_t *test, const char *needle) {
    run(false, input_text(), &capture);
    CHECK(test, capture_has(&capture, needle));
    CHECK_EQ_STR(test, harness_describe(&capture), "hello\ncatalog 0 0 ''\ncreate 0 0 0 's' ''\ncommit 0\n");
}

static const char update_start[] = "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[";
static const char data_start[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"value\":";
static const uint32_t long_text = 8000;
static const uint32_t long_id = protocol_id_cap - 4;

static void fill_message_depth(uint32_t value) {
    input_put(data_start);
    input_repeat("[", value);
    input_put("1");
    input_repeat("]", value);
    input_put("}}\n");
}

static void fill_string_bytes(uint32_t value) {
    input_put(data_start);
    input_put("\"");
    input_repeat("a", value + 1);
    input_put("\"}}\n");
}

static void fill_number_bytes(uint32_t value) {
    input_put(data_start);
    input_repeat("1", value + 1);
    input_put("}}\n");
}

static void fill_identifier_bytes(uint32_t value) {
    input_put(update_start);
    input_put("{\"id\":\"");
    input_repeat("a", value + 1);
    input_put("\",\"component\":\"T\"}]}}\n");
}

static void fill_key_bytes(uint32_t value) {
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\",\"");
    input_repeat("k", value + 1);
    input_put("\":1}]}}\n");
}

static void put_short_id(uint32_t index) {
    static const char letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    static const uint32_t base = sizeof letters - 1;
    char text[] = {letters[index / base / base % base], letters[index / base % base], letters[index % base], 0};
    input_put(text);
}

static void fill_component_id_bytes(uint32_t value) {
    input_put(update_start);
    for (uint32_t i = 0; i <= value / (long_id + 8); i++) {
        input_put(i == 0 ? "{\"id\":\"" : ",{\"id\":\"");
        input_repeat("a", long_id);
        input_number(i);
        input_put("\",\"component\":\"T\"}");
    }
    input_put("]}}\n");
}

static void fill_surfaces(uint32_t value) {
    for (uint32_t i = 0; i < value; i++) {
        input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"x");
        input_number(i);
        input_put("\"}}\n");
    }
}

static void fill_catalogs(uint32_t value) {
    input_put(update_start);
    for (uint32_t i = 0; i < value; i++) {
        input_put(i == 0 ? "{\"id\":\"p" : ",{\"id\":\"p");
        input_number(i);
        input_put("\",\"component\":\"T\",\"@catalogId\":\"c");
        input_number(i);
        input_put("\"}");
    }
    input_put("]}}\n");
}

static void fill_components(uint32_t value) {
    static const uint32_t batch = 512;
    for (uint32_t i = 0; i <= value; i++) {
        input_put(i % batch == 0 ? update_start : ",");
        input_put("{\"id\":\"");
        put_short_id(i);
        input_put("\",\"component\":\"T\"}");
        input_put(i % batch == batch - 1 || i == value ? "]}}\n" : "");
    }
}

static void fill_component_properties(uint32_t value) {
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\"");
    for (uint32_t i = 0; i <= value; i++) {
        input_put(",\"k");
        input_number(i);
        input_put("\":1");
    }
    input_put("}]}}\n");
}

static void fill_child_references(uint32_t value) {
    static const uint32_t per_list = records_cap_program_ops - 1;
    input_put(update_start);
    input_put("{\"id\":\"a\",\"component\":\"T\"}");
    for (uint32_t i = 0; i <= value / per_list; i++) {
        input_put(",{\"id\":\"p");
        input_number(i);
        input_put("\",\"component\":\"T\",\"children\":[\"a\"");
        input_repeat(",\"a\"", per_list - 1);
        input_put("]}");
    }
    input_put("]}}\n");
}

static void fill_component_depth(uint32_t value) {
    input_put(update_start);
    for (uint32_t i = 0; i <= value + 1; i++) {
        input_put(i == 0 ? "{\"id\":\"c" : ",{\"id\":\"c");
        input_number(i);
        input_put("\",\"component\":\"T\",\"child\":\"c");
        input_number(i + 1);
        input_put("\"}");
    }
    input_put("]}}\n");
}

static void fill_value_ops(uint32_t value) {
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\",\"v\":[1");
    input_repeat(",1", value - 1);
    input_put("]}]}}\n");
}

static void fill_value_steps(uint32_t value) {
    static const uint32_t deep = 16;
    static const uint32_t steps = 3;
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\",\"v\":[1");
    for (uint32_t i = 0; i <= value / (deep * steps); i++) {
        input_put(",");
        input_repeat("{\"@call\":\"f\",\"args\":{\"a\":", deep);
        input_put("1");
        input_repeat("}}", deep);
    }
    input_put("]}]}}\n");
}

static void fill_value_bytes(uint32_t value) {
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\",\"v\":[\"\"");
    for (uint32_t i = 0; i <= value / long_text; i++) {
        input_put(",\"");
        input_repeat("x", long_text);
        input_put("\"");
    }
    input_put("]}]}}\n");
}

static void fill_texts(uint32_t value, const char *before, const char *after) {
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\"");
    for (uint32_t i = 0; i <= value / long_text; i++) {
        input_put(before);
        input_number(i);
        input_put(after);
        input_repeat("x", long_text);
        input_put("\"");
    }
    input_put("}]}}\n");
}

static void fill_component_texts(uint32_t value) {
    fill_texts(value, "},{\"id\":\"p", "\",\"component\":\"T\",\"t\":\"");
}

static void fill_component_bytes(uint32_t value) {
    fill_texts(value, ",\"t", "\":\"");
}

static void fill_data_nodes(uint32_t value) {
    input_put(data_start);
    input_put("[1");
    input_repeat(",1", value);
    input_put("]}}\n");
}

static void fill_data_bytes(uint32_t value) {
    input_put(data_start);
    for (uint32_t i = 0; i <= value / long_text; i++) {
        input_put(i == 0 ? "[\"" : ",\"");
        input_repeat("x", long_text);
        input_put("\"");
    }
    input_put("]}}\n");
}

static void fill_data_path_bytes(uint32_t value) {
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/");
    input_repeat("a", value);
    input_put("\",\"value\":1}}\n");
}

static void fill_list_index(uint32_t value) {
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/l/");
    input_number(value + 1);
    input_put("\",\"value\":1}}\n");
}

static void fill_flat_path_bytes(uint32_t value) {
    static const uint32_t key = 1000;
    input_put(data_start);
    for (uint32_t i = 0; i <= value / key; i++) {
        input_put("{\"");
        input_repeat("k", key);
        input_put("\":");
    }
    input_put("1");
    input_repeat("}", value / key + 1);
    input_put("}}\n");
}

static void fill_template_depth(uint32_t value) {
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\",\"t\":{\"@call\":\"formatString\",\"args\":{\"value\":\"");
    input_repeat("${", value + 1);
    input_put("x");
    input_repeat("}", value + 1);
    input_put("\"}}}]}}\n");
}

static void fill_window_length(uint32_t value) {
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/l\",\"value\":[],\"juiWindow\":{\"length\":");
    input_number(value + 1);
    input_put("}}}\n");
}

typedef void (*CapFill)(uint32_t value);

typedef struct {
    uint32_t limit;
    CapFill fill;
    const char *path;
    bool exact;
} CapCase;

#define ZEROS "/0/0/0/0/0/0/0/0"

static const CapCase cap_cases[protocol_limit_count] = {
    {protocol_limit_message_depth, fill_message_depth, "/value" ZEROS ZEROS ZEROS ZEROS ZEROS ZEROS, true},
    {protocol_limit_string_bytes, fill_string_bytes, "/value", true},
    {protocol_limit_number_bytes, fill_number_bytes, "/value", true},
    {protocol_limit_identifier_bytes, fill_identifier_bytes, "/components/0/id", true},
    {protocol_limit_key_bytes, fill_key_bytes, "/components/0/kkkkkkkk", false},
    {protocol_limit_component_id_bytes, fill_component_id_bytes, "/components/281/id", true},
    {protocol_limit_surfaces, fill_surfaces, "/surfaceId", true},
    {protocol_limit_catalogs, fill_catalogs, "/components/15/@catalogId", true},
    {protocol_limit_components, fill_components, "/components", true},
    {protocol_limit_component_properties, fill_component_properties, "/components/0/k256", true},
    {protocol_limit_child_references, fill_child_references, "", true},
    {protocol_limit_component_depth, fill_component_depth, NULL, true},
    {protocol_limit_value_ops, fill_value_ops, "/components/0/v", true},
    {protocol_limit_value_bytes, fill_value_bytes, "/components/0/v", true},
    {protocol_limit_message_bytes, fill_component_texts, "/components/19/t", true},
    {protocol_limit_data_nodes, fill_data_nodes, "/value", true},
    {protocol_limit_data_bytes, fill_data_bytes, "/value", true},
    {protocol_limit_data_path_bytes, fill_data_path_bytes, "/path", true},
    {protocol_limit_list_index, fill_list_index, "/path", true},
    {protocol_limit_flat_path_bytes, fill_flat_path_bytes, "/path", true},
    {protocol_limit_template_depth, fill_template_depth, "/components/0/t/args/value", true},
    {protocol_limit_window_length, fill_window_length, "/juiWindow/length", true},
    {protocol_limit_pending_calls, NULL, NULL, true},
    {protocol_limit_property_bytes, fill_component_texts, "/components", true},
    {protocol_limit_component_bytes, fill_component_bytes, "/components/0", true},
    {protocol_limit_value_steps, fill_value_steps, "/components/0/v", true},
};

static char needle[2048];
static uint32_t needle_used;

static void needle_put(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    if (needle_used + length < sizeof needle) {
        memcpy(needle + needle_used, text, length);
        needle_used += length;
        needle[needle_used] = 0;
    }
}

static const char *named_by(const CapCase *entry) {
    static const char *const names[protocol_limit_count] = {
        [protocol_limit_key_bytes] = "p (T): ",
        [protocol_limit_catalogs] = "p15 (T): ",
        [protocol_limit_component_properties] = "p (T): ",
        [protocol_limit_value_ops] = "p (T): ",
        [protocol_limit_value_steps] = "p (T): ",
        [protocol_limit_value_bytes] = "p (T): ",
        [protocol_limit_message_bytes] = "p18 (T): ",
        [protocol_limit_template_depth] = "p (T): ",
        [protocol_limit_component_bytes] = "p (T): ",
    };
    static char longest[protocol_id_cap + 3];
    if (entry->limit == protocol_limit_component_id_bytes) {
        memset(longest, 'a', long_id);
        memcpy(longest + long_id, "281: ", sizeof "281: ");
        return longest;
    }
    return names[entry->limit] != NULL ? names[entry->limit] : "";
}

static const char *refusal_of(const CapCase *entry) {
    const ProtocolLimit *limit = &protocol_limits[entry->limit];
    needle_used = 0;
    needle_put("{\"code\":\"");
    needle_put(records_code_names[limit->code]);
    needle_put("\",\"surfaceId\":\"");
    needle_put(entry->limit == protocol_limit_surfaces ? "x15\"" : "s\"");
    needle_put(entry->path != NULL ? ",\"path\":\"" : "");
    needle_put(entry->path != NULL ? entry->path : "");
    needle_put(entry->exact && entry->path != NULL ? "\"" : "");
    needle_put(entry->exact ? ",\"message\":\"" : "");
    needle_put(entry->exact ? named_by(entry) : "");
    needle_put(entry->exact ? limit->message : "");
    return needle;
}

static const char *message_of(const CapCase *entry) {
    needle_used = 0;
    needle_put("\"message\":\"");
    needle_put(named_by(entry));
    needle_put(protocol_limits[entry->limit].message);
    bool listed = entry->limit == protocol_limit_value_ops || entry->limit == protocol_limit_value_steps || entry->limit == protocol_limit_value_bytes;
    const char *end = entry->limit == protocol_limit_property_bytes ? "; this message needs " : "\"}}\n";
    needle_put(listed ? "; the list has " : end);
    return needle;
}

static void every_cap_refuses(ctest_t *test) {
    for (uint32_t i = 0; i < protocol_limit_count; i++) {
        const CapCase *entry = &cap_cases[i];
        CHECK_EQ_U64(test, entry->limit, i);
        if (entry->fill == NULL) {
            continue;
        }
        start_built();
        entry->fill(protocol_limits[entry->limit].value);
        run(false, input_text(), &capture);
        CHECK(test, capture_has(&capture, refusal_of(entry)));
        CHECK(test, capture_has(&capture, message_of(entry)));
        CHECK_EQ_U64(test, protocol.errors, 1);
    }
}

static void data_path_rules(ctest_t *test) {
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/__proto__\",\"value\":1}}\n");
    expect_refusal(test, "\"message\":\"Forbidden path segment\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a~2\",\"value\":1}}\n");
    expect_refusal(test, "\"message\":\"path must be a JSON Pointer; begin it with /\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a\",\"value\":\"t\"}}\n");
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a/b\",\"value\":1}}\n");
    run(false, input_text(), &capture);
    CHECK(test, capture_has(&capture, "\"message\":\"Cannot set path through a primitive value\""));
}

static void component_rules(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"id\":\"1p\",\"component\":\"T\"}", "1p: Component id must begin with a letter or _ and go on with letters, digits or _"},
        {"{\"id\":\"p\",\"component\":\"Surface\"}", "/components/0/component\",\"message\":\"p (Surface): Surface cannot be sent"},
        {"{\"component\":\"T\"}", "/components/0/id\",\"message\":\"Component is missing id"},
        {"{\"id\":\"p\"}", "/components/0/component\",\"message\":\"p: Component is missing component"},
        {"{\"id\":\"p\",\"component\":\"T\",\"@bad\":1}", "INVALID_RESERVED_KEY\",\"surfaceId\":\"s\",\"path\":\"/components/0/@bad"},
        {"{\"id\":\"p\",\"component\":\"T\",\"v\":{\"@bad\":1}}", "INVALID_RESERVED_KEY\",\"surfaceId\":\"s\",\"path\":\"/components/0/v/@bad"},
        {"{\"id\":\"p\",\"component\":\"T\",\"v\":{\"@path\":1}}", "\"message\":\"p (T): @path must be a string"},
        {"{\"id\":\"p\",\"component\":\"T\",\"v\":{\"@call\":\"f\",\"args\":[]}}", "\"message\":\"p (T): args must be an object"},
        {"{\"id\":\"p\",\"component\":\"T\",\"v\":{\"@call\":\"@index\",\"args\":{\"x\":1}}}", "\"message\":\"p (T): @index only takes an offset"},
        {"{\"id\":\"p\",\"id\":\"q\",\"component\":\"T\"}", "\"message\":\"p: Duplicate component field"},
        {"{\"id\":\"p\",\"component\":\"T\"},7", "\"path\":\"/components/1\",\"message\":\"Component must be an object"},
        {"7", "\"path\":\"/components/0\",\"message\":\"Component must be an object"},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        start_built();
        input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[");
        input_put(cases[i][0]);
        input_put("]}}\n");
        expect_refusal(test, cases[i][1]);
    }
}

static void long_child_list_streams(ctest_t *test) {
    static const uint32_t long_children = 500;
    start_built();
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\",\"children\":[\"c0\"");
    for (uint32_t i = 1; i < long_children; i++) {
        input_put(",\"c");
        input_number(i);
        input_put("\"");
    }
    input_put("]}]}}\n");
    run(false, input_text(), &capture);
    const char *text = harness_describe(&capture);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(text, "children 0 0 'children' list 1 2 3 ") != NULL);
    CHECK(test, strstr(text, " 499 500\n") != NULL);
}

static void long_literals_are_kept(ctest_t *test) {
    static const uint32_t numbers = records_program_values - 1;
    static const uint32_t options = numbers / 5;
    start_built();
    fill_value_ops(numbers);
    input_put(update_start);
    input_put("{\"id\":\"q\",\"component\":\"T\",\"options\":[{\"label\":\"a\",\"value\":\"a\"}");
    input_repeat(",{\"label\":\"b\",\"value\":\"b\"}", options - 1);
    input_put("]}]}}\n");
    run(false, input_text(), &capture);
    const char *text = harness_describe(&capture);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(text, "\nproperty 0 0 'v'") != NULL && strstr(text, "\nproperty 0 1 'options'") != NULL);
}

static void mixed_child_list_stays_value(ctest_t *test) {
    start_built();
    input_put(update_start);
    input_put("{\"id\":\"p\",\"component\":\"T\",\"children\":[\"a\",\"b\",1]}]}}\n");
    run(false, input_text(), &capture);
    const char *text = harness_describe(&capture);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(text, "\nchildren ") == NULL);
    CHECK(test, strstr(text, "\nproperty 0 0 'children'") != NULL);
}

static void capabilities_list_catalogs_and_limits(ctest_t *test) {
    static uint8_t line[2048];
    ProtocolConfig config = protocol_config_default();
    uint32_t length = protocol_capabilities(&config, line, sizeof line);
    needle_used = 0;
    needle_put("{\"1.0\":{\"supportedCatalogIds\":[\"");
    needle_put(config.catalogs[0]->catalog_id);
    needle_put("\"]},\"org_simplesoftware_jui_limits\":{");
    for (uint32_t i = 0; i < protocol_limit_count; i++) {
        needle_put(i == 0 ? "\"" : ",\"");
        needle_put(protocol_limits[i].name);
        needle_put("\":");
        input_start();
        input_number(protocol_limits[i].value);
        needle_put(input_text());
    }
    needle_put("},\"org_simplesoftware_jui_window\":{},\"org_simplesoftware_jui_log\":{},\"org_simplesoftware_jui_answered\":{},");
    needle_put("\"org_simplesoftware_jui_basic\":");
    needle_put(protocol_catalog_basic_extensions);
    needle_put("}\n");
    CHECK_EQ_MEM(test, line, length, needle, needle_used);
    CHECK_EQ_STR(test, protocol_limits_key, "org_simplesoftware_jui_limits");
    CHECK_EQ_U64(test, protocol_capabilities(&config, line, length - 1), 0);
}

static void capabilities_list_basic_extensions(ctest_t *test) {
    static uint8_t line[2048];
    ProtocolConfig config = protocol_config_default();
    uint32_t length = protocol_capabilities(&config, line, sizeof line - 1);
    line[length] = 0;
    CHECK(test, strstr((const char *)line, "\"org_simplesoftware_jui_basic\":{\"Text\":[\"juiVerbatim\",\"juiTone\",\"juiStrong\",\"juiSize\"],"
                                           "\"TextField\":[\"readOnly\",\"maxLength\",\"disabled\"],"
                                           "\"Button\":[\"juiShortcut\",\"juiBusy\",\"juiBusyOnPress\",\"juiTone\"],\"Icon\":[\"juiTone\"],"
                                           "\"Card\":[\"juiTone\"],\"Column\":[\"juiRows\",\"juiRowLines\",\"juiShown\"],"
                                           "\"List\":[\"juiSelection\",\"juiSelectionMode\",\"juiRows\",\"juiRowLines\"],"
                                           "\"CheckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\"],\"Slider\":[\"disabled\"],"
                                           "\"DateTimeInput\":[\"disabled\"],\"functions\":[\"juiAdd\",\"juiSubtract\",\"juiMultiply\"") != NULL);
    config.catalog_count = 0;
    length = protocol_capabilities(&config, line, sizeof line - 1);
    line[length] = 0;
    CHECK(test, length > 0 && strstr((const char *)line, "org_simplesoftware_jui_basic") == NULL);
}

CTEST_SUITE("caps",
            {"every_cap_refuses", every_cap_refuses},
            {"capabilities_list_catalogs_and_limits", capabilities_list_catalogs_and_limits},
            {"capabilities_list_basic_extensions", capabilities_list_basic_extensions},
            {"data_path_rules", data_path_rules},
            {"component_rules", component_rules},
            {"long_child_list_streams", long_child_list_streams},
            {"long_literals_are_kept", long_literals_are_kept},
            {"mixed_child_list_stays_value", mixed_child_list_stays_value})
