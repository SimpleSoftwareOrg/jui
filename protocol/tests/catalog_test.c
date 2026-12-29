#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

static void run_default(bool strict, const char *input) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, strict, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static bool described(const char *needle) {
    return strstr(harness_describe(&capture), needle) != NULL;
}

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define SURFACE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\",\"components\":["

static void basic_is_registered_by_default(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    CHECK(test, !config.strict);
    CHECK_EQ_U64(test, config.catalog_count, 1);
    CHECK_EQ_STR(test, config.catalogs[0]->catalog_id, BASIC);
    CHECK_EQ_STR(test, config.catalogs[0]->version, "1.0");
    CHECK_EQ_U64(test, config.catalogs[0]->type_count, 18);
    CHECK_EQ_U64(test, config.catalogs[0]->function_count, 14);
}

static void properties_get_their_slots(ctest_t *test) {
    run_default(false,
                SURFACE "{\"id\":\"root\",\"component\":\"Modal\",\"trigger\":\"t\",\"content\":\"c\"},"
                        "{\"id\":\"t\",\"component\":\"Text\",\"text\":\"Hi\",\"variant\":\"body\",\"extra\":1},"
                        "{\"id\":\"c\",\"component\":\"Column\",\"children\":[\"t\"]}]}}\n");
    CHECK_EQ_STR(test, harness_describe(&capture),
                 "hello\ncatalog 0 18 '" BASIC "'\ncreate 0 0 0 's' '" BASIC "'\ncomponent 0 0 0 10 0 'root' 'Modal'\n"
                 "children 0 0 'trigger'#0 list 1\nchildren 0 0 'content'#1 list 2\ncomponent 0 1 0 0 3 't' 'Text'\n"
                 "property 0 1 'text'#0 'Hi'\nproperty 0 1 'variant'#1 'body'\nproperty 0 1 'extra' 1\n"
                 "component 0 2 0 6 0 'c' 'Column'\nchildren 0 2 'children'#0 list 1\ncommit 0\n");
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static void schemas_are_checked(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"variant\":\"huge\"}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Button\",\"child\":\"root\"}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@checks\":[]}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Gauge\"}]}}\n";
    run_default(false, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/variant\",\"message\":\"root (Text): \\\"variant\\\" is \\\"huge\\\"; one of caption, body\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/action\",\"message\":\"root (Button): \\\"action\\\" is missing\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/@checks\","
            "\"message\":\"root (Text): \\\"@checks\\\" is not for this component; its type is not checkable\""));
    CHECK(test, capture_has(&capture, "\"message\":\"root (Gauge): Unknown component type for the catalog\""));
    CHECK_EQ_U64(test, protocol.errors, 4);
}

static void strict_mode_closes_schemas(ctest_t *test) {
    run_default(true, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":1}]}}\n");
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/extra\",\"message\":\"root (Text): \\\"extra\\\" is unknown; one of "));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void a_misspelt_property_is_told_and_left_out(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":1}]}}\n");
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/extra\",\"message\":\"root (Text): \\\"extra\\\" is unknown; one of text, "));
    CHECK(test, capture_has(&capture, "; left out\"}}"));
    CHECK(test, described("'root' 'Text'\nproperty 0 0 'text'"));
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static void a_misspelt_property_is_told_once(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"a\",\"b\",\"c\"]},"
                       "{\"id\":\"a\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":1},"
                       "{\"id\":\"b\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":2},"
                       "{\"id\":\"c\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":3,\"other\":4}]}}\n"
                       "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
                       "{\"id\":\"a\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":1}]}}\n");
    CHECK(test, capture_has(&capture, "a (Text): \\\"extra\\\" is unknown; one of text, "));
    CHECK(test, capture_has(&capture, "c (Text): \\\"other\\\" is unknown; one of text, "));
    CHECK_EQ_U64(test, protocol.errors, 2);
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static void a_new_surface_is_told_again(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":1}]}}\n"
                       "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n"
                       "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\"}}\n"
                       "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
                       "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"extra\":1}]}}\n");
    CHECK_EQ_U64(test, protocol.errors, 2);
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static void a_misspelt_required_property_is_refused(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"txet\":\"Hi\"}]}}\n");
    CHECK(test, capture_has(&capture, "root (Text): \\\"txet\\\" is unknown; one of text, "));
    CHECK(test, capture_has(&capture, "; \\\"text\\\" is missing\"}}"));
    CHECK(test, !capture_has(&capture, "left out"));
}

static void calls_resolve_functions(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatNumber\",\"args\":{\"value\":3}}}]}}\n");
    CHECK(test, described("property 0 0 'text'#0 [ s:value n:3 object:1 call:formatNumber/1.6 ]"));
    CHECK_EQ_U64(test, capture.json_used, 0);
}

static void calls_are_checked(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatNumber\",\"args\":{\"value\":true}}}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatNumber\",\"args\":{}}}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"@shout\",\"args\":{}}}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"f\",\"catalogId\":\"elsewhere\",\"args\":{}}}]}}\n";
    run_default(false, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text/args/value\",\"message\":\"root (Text): Argument does not match the function's schema\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text/args/value\",\"message\":\"root (Text): Function call is missing a required argument\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text\",\"message\":\"root (Text): Unknown system function\""));
    CHECK(test, capture_has(&capture, "\"CATALOG_NOT_FOUND\",\"surfaceId\":\"s\",\"path\":\"/components/0/text\""));
    CHECK_EQ_U64(test, protocol.errors, 4);
}

static void call_names_are_identifiers(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"not-a-function\"}}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"shout\",\"args\":{\"bad-arg\":1}}}]}}\n" SURFACE
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"shout_\u00e9\",\"args\":{\"_arg1\":1}}}]}}\n";
    run_default(false, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text\",\"message\":\"root (Text): Function name must be a UAX #31 identifier\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text/args/bad-arg\",\"message\":\"root (Text): Argument name must be a UAX #31 identifier\""));
    CHECK_EQ_U64(test, protocol.errors, 2);
}

static void unknown_functions_in_strict_mode(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"shout\",\"args\":{}}}]}}\n";
    run_default(false, input);
    CHECK(test, described("property 0 0 'text'#0 [ object:0 call:shout/1 ]"));
    CHECK_EQ_U64(test, protocol.errors, 0);
    run_default(true, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text\",\"message\":\"root (Text): Unrecognized function\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

#define LATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"components\":["
#define LATE_END "],\"catalogId\":\"" BASIC "\"}}\n"
#define NUMBER_TEXT "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatNumber\",\"args\":{\"value\":"

static void calls_resolve_in_either_key_order(ctest_t *test) {
    run_default(true, SURFACE NUMBER_TEXT "3}}}]}}\n");
    CHECK(test, described("property 0 0 'text'#0 [ s:value n:3 object:1 call:formatNumber/1.6 ]"));
    run_default(true, LATE NUMBER_TEXT "3}}}" LATE_END);
    CHECK(test, described("property 0 0 'text'#0 [ s:value n:3 object:1 call:formatNumber/1.6 ]"));
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void calls_are_checked_when_the_catalog_comes_last(ctest_t *test) {
    static const char input[] = LATE NUMBER_TEXT "true}}}" LATE_END LATE "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"shout\"}}" LATE_END
        LATE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":{\"label\":{\"@call\":\"formatNumber\"}}}" LATE_END;
    run_default(true, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text/args/value\",\"message\":\"root (Text): Argument does not match the function's schema\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/text\",\"message\":\"root (Text): Unrecognized function\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/@accessibility/label/args/value\","
            "\"message\":\"root (Text): Function call is missing a required"));
    CHECK_EQ_U64(test, protocol.errors, 3);
    CHECK_EQ_STR(test, harness_describe(&capture), "hello\n");
}

static void calls_need_a_default_catalog(ctest_t *test) {
    static const char component[] = "{\"id\":\"root\",\"component\":\"Text\",\"@catalogId\":\"" BASIC "\",\"text\":{\"@call\":\"formatNumber\","
                                    "\"args\":{\"value\":3}}}";
    input_start();
    input_put(LATE);
    input_put(component);
    input_put("]}}\n");
    run_default(false, input_text());
    CHECK(test, capture_has(&capture, "\"code\":\"CATALOG_NOT_FOUND\",\"surfaceId\":\"s\",\"path\":\"/components/0/text\","
                                      "\"message\":\"root (Text): Surface has no default catalogId\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void legacy_envelope_keys(ctest_t *test) {
    static const char input[] = SURFACE "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\","
                                        "\"metadata\":{\"extensions\":{\"com_example_x\":1}},\"catalogId\":\"" BASIC "\"}]}}\n" SURFACE
                                        "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\","
                                        "\"metadata\":{\"extensions\":{\"com.example\":1}}}]}}\n" SURFACE
                                        "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"metadata\":{\"other\":1}}]}}\n";
    run_default(true, input);
    CHECK(test, described("property 0 0 '@metadata' [ s:extensions s:com_example_x n:1 object:1 object:1 ]"));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/metadata\",\"message\":\"root (Text): Extension key must be a UAX #31 identifier\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/metadata\",\"message\":\"root (Text): metadata only holds an extensions object\""));
    CHECK_EQ_U64(test, protocol.errors, 2);
}

static void templates_need_a_path(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"List\",\"children\":{\"componentId\":\"row\"}},"
                               "{\"id\":\"row\",\"component\":\"Text\",\"text\":\"Hi\"}]}}\n");
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/children\","
            "\"message\":\"root (List): \\\"children\\\" is an object; a list of component ids or {\\\"componentId\\\", \\\"path\\\"}\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static const RecordsCatalog *announced(uint32_t slot) {
    const uint8_t *bytes = harness_records(&capture);
    for (uint32_t offset = 0; offset < capture.records_used;) {
        uint32_t length = records_check(bytes + offset, capture.records_used - offset);
        const void *view = bytes + offset;
        const RecordsCatalog *record = view;
        if (length == 0) {
            break;
        }
        if (record->header.kind == records_kind_catalog && record->catalog == slot) {
            return record;
        }
        offset += length;
    }
    return NULL;
}

static uint64_t announced_hash(uint32_t slot) {
    const RecordsCatalog *record = announced(slot);
    return record != NULL ? record->catalog_hash : UINT64_MAX;
}

static uint16_t hints[2 * records_cap_type];
static ProtocolCatalog hinted;

static void catalog_records_carry_size_hints(ctest_t *test) {
    const ProtocolCatalog *const list[] = {&hinted};
    hinted = protocol_catalog_basic;
    hints[2] = 120;
    hints[3] = 48;
    hinted.size_hints = hints;
    harness_open(&protocol, false, list, 1);
    harness_reset(&capture);
    harness_run(&protocol, SURFACE "]}}\n", 0, &capture);
    const RecordsCatalog *record = announced(0);
    uint16_t second[2] = {0, 0};
    CHECK(test, record != NULL && record->size_hints.length == hinted.type_count * sizeof second);
    memcpy(second, record != NULL ? records_span_bytes(&record->header, record->size_hints) + sizeof second : (const uint8_t *)second,
           sizeof second);
    CHECK_EQ_U64(test, second[0], 120);
    CHECK_EQ_U64(test, second[1], 48);
    run_default(false, SURFACE "]}}\n");
    CHECK_EQ_U64(test, announced(0)->size_hints.length, 0);
}

static void catalog_records_carry_the_hash(ctest_t *test) {
    run_default(false, SURFACE "]}}\n");
    CHECK_EQ_U64(test, protocol_catalog_basic.hash, 0x4d625000da803693u);
    CHECK_EQ_U64(test, announced_hash(0), protocol_catalog_basic.hash);
    harness_open(&protocol, false, NULL, 0);
    harness_reset(&capture);
    harness_run(&protocol, SURFACE "]}}\n", 0, &capture);
    CHECK(test, described("catalog 0 0 '" BASIC "'"));
    CHECK_EQ_U64(test, announced_hash(0), 0);
}

#define TABS "{\"id\":\"root\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"A\",\"child\":\"a\"},"
#define TEXT(ident) "{\"id\":\"" ident "\",\"component\":\"Text\",\"text\":\"x\"}"

static void tabs_send_one_child_per_tab(ctest_t *test) {
    run_default(true, SURFACE TABS "{\"title\":\"B\",\"child\":\"b\"},{\"child\":\"c\",\"title\":\"C\"}]},"
                TEXT("a") "," TEXT("b") "," TEXT("c") "]}}\n");
    CHECK(test, described("component 0 0 0 9 1 'root' 'Tabs'\nproperty 0 0 'tabs'#0 [ s:title s:A s:child s:a object:2 s:title s:B s:child s:b "
                          "object:2 s:child s:c s:title s:C object:2 list:3 ]\nchildren 0 0 'tabs/0/child'#0 list 1\n"
                          "children 0 0 'tabs/1/child'#0 list 2\nchildren 0 0 'tabs/2/child'#0 list 3\ncomponent 0 1 0 0 1 'a' 'Text'\n"));
    CHECK_EQ_U64(test, capture.json_used, 0);
}

static void modal_children_keep_json_order(ctest_t *test) {
    run_default(false, SURFACE "{\"id\":\"root\",\"component\":\"Modal\",\"trigger\":\"t\",\"weight\":2,\"content\":\"c\"}]}}\n");
    CHECK(test, described("component 0 0 0 10 1 'root' 'Modal'\nchildren 0 0 'trigger'#0 list 1\nproperty 0 0 'weight'#2 2\n"
                          "children 0 0 'content'#1 list 2\ncommit 0\n"));
    CHECK_EQ_U64(test, capture.json_used, 0);
}

static void pointer_named_properties_stay_properties(ctest_t *test) {
    run_default(true, SURFACE "{\"id\":\"root\",\"component\":\"Tabs\",\"tabs\":[],\"tabs/0/child\":\"x\"}]}}\n");
    CHECK(test, capture_has(&capture, "\"message\":\"root (Tabs): \\\"tabs/0/child\\\" is unknown; one of "));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void tab_children_are_edges(ctest_t *test) {
    run_default(true, SURFACE TABS "{\"title\":\"B\",\"child\":\"gone\"}]}," TEXT("a") "]}}\n");
    CHECK(test, capture_has(&capture, "\"INTEGRITY_ERROR\",\"surfaceId\":\"s\",\"path\":\"/components/0/tabs/1/child\","
            "\"message\":\"root: Dangling reference"));
    CHECK_EQ_U64(test, protocol.errors, 1);
    run_default(false, SURFACE TABS "{\"title\":\"B\",\"child\":\"b\"}]},{\"id\":\"a\",\"component\":\"Card\",\"child\":\"root\"}," TEXT("b") "]}}\n");
    CHECK(test, capture_has(&capture, "\"RECURSION_LIMIT_EXCEEDED\",\"surfaceId\":\"s\",\"message\":\"Circular reference detected\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void cycles_pass_when_allowed(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, true, config.catalogs, config.catalog_count);
    protocol.allowed = protocol_allow_cycles;
    harness_reset(&capture);
    harness_run(&protocol, SURFACE "{\"id\":\"root\",\"component\":\"Card\",\"child\":\"a\"},"
                           "{\"id\":\"a\",\"component\":\"Card\",\"child\":\"root\"}]}}\n", 0, &capture);
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK(test, described("commit 0\n"));
    run_default(true, SURFACE "{\"id\":\"root\",\"component\":\"Card\",\"child\":\"root\"}]}}\n");
    CHECK(test, capture_has(&capture, "\"message\":\"Self-reference detected\""));
}

static const char small_strings[] = "Text\000Button\000Column\000text";
static const CatalogType small_types[] = {{0, catalog_type_declared, 0, 1, 0, 0, 0, 0, 0, 0}, {5, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {12, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty small_properties[] = {{19, catalog_kind_any, catalog_property_required, 0, 0, 0}};
static const ProtocolCatalog small = {"basic", "1.0", small_strings, NULL, small_types, small_properties, NULL, 3, 0, catalog_open_functions,
                                      NULL, 0, NULL, NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const small_list[] = {&small};

static void catalogs_validate(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"id\":\"p\",\"component\":\"Image\"}", "\"message\":\"p (Image): Unknown component type for the catalog"},
        {"{\"id\":\"p\",\"component\":\"Text\"}", "\"path\":\"/components/0/text\",\"message\":\"p (Text): \\\"text\\\" is missing"},
        {"{\"id\":\"p\",\"component\":\"Text\",\"@catalogId\":\"other\"}", "CATALOG_NOT_FOUND\",\"surfaceId\":\"s\",\"path\":\"/components/0/component"},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        input_start();
        input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"basic\",\"components\":[");
        input_put(cases[i][0]);
        input_put("]}}\n");
        harness_open(&protocol, false, small_list, 1);
        harness_reset(&capture);
        harness_run(&protocol, input_text(), 0, &capture);
        CHECK(test, capture_has(&capture, cases[i][1]));
        CHECK_EQ_STR(test, harness_describe(&capture), "hello\n");
    }
}

static const uint8_t main_outbox_bytes[] = {
    0x20,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x8c,0xfa,0xeb,0x27,0xf3,0xe1,0x17,
    0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x78,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x12,0x00,0x00,0x00,0x93,0x36,0x80,0xda,0x00,0x50,0x62,0x4d,0x38,0x00,0x00,0x00,0x3f,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x68,0x74,0x74,0x70,0x73,0x3a,0x2f,0x2f,
    0x61,0x32,0x75,0x69,0x2e,0x6f,0x72,0x67,0x2f,0x73,0x70,0x65,0x63,0x69,0x66,0x69,0x63,0x61,0x74,0x69,0x6f,0x6e,0x2f,0x76,
    0x31,0x5f,0x30,0x2f,0x63,0x61,0x74,0x61,0x6c,0x6f,0x67,0x73,0x2f,0x62,0x61,0x73,0x69,0x63,0x2f,0x63,0x61,0x74,0x61,0x6c,
    0x6f,0x67,0x2e,0x6a,0x73,0x6f,0x6e,0x00,0x78,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x30,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x38,0x00,0x00,0x00,0x3f,0x00,0x00,0x00,0x73,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x68,0x74,0x74,0x70,0x73,0x3a,0x2f,0x2f,
    0x61,0x32,0x75,0x69,0x2e,0x6f,0x72,0x67,0x2f,0x73,0x70,0x65,0x63,0x69,0x66,0x69,0x63,0x61,0x74,0x69,0x6f,0x6e,0x2f,0x76,
    0x31,0x5f,0x30,0x2f,0x63,0x61,0x74,0x61,0x6c,0x6f,0x67,0x73,0x2f,0x62,0x61,0x73,0x69,0x63,0x2f,0x63,0x61,0x74,0x61,0x6c,
    0x6f,0x67,0x2e,0x6a,0x73,0x6f,0x6e,0x00,0x48,0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x0a,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x38,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x72,0x6f,0x6f,0x74,0x00,0x00,0x00,0x00,
    0x4d,0x6f,0x64,0x61,0x6c,0x00,0x00,0x00,0x50,0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x40,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x48,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x74,0x72,0x69,0x67,0x67,0x65,0x72,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x48,0x00,0x00,0x00,0x07,0x00,0x00,0x00,
    0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x02,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x40,0x00,0x00,0x00,0x06,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x77,0x65,0x69,0x67,0x68,0x74,0x00,0x00,0x50,0x00,0x00,0x00,0x08,0x00,0x00,0x00,
    0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0xff,0xff,0xff,0xff,
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x48,0x00,0x00,0x00,0x04,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x63,0x6f,0x6e,0x74,0x65,0x6e,0x74,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x48,0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x09,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x38,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x40,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x74,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x54,0x61,0x62,0x73,0x00,0x00,0x00,0x00,
    0xd8,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x09,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x40,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x48,0x00,0x00,0x00,0x8c,0x00,0x00,0x00,0x74,0x61,0x62,0x73,0x00,0x00,0x00,0x00,
    0x06,0x00,0x00,0x00,0x0c,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x00,0x00,0x00,
    0x05,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x85,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x86,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x05,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x8b,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x02,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x74,0x69,0x74,0x6c,0x65,0x41,0x63,0x68,0x69,0x6c,0x64,0x63,0x00,0x00,0x00,0x00,
    0x58,0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x0a,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x0c,0x00,0x00,0x00,
    0x50,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x74,0x61,0x62,0x73,0x2f,0x30,0x2f,0x63,
    0x68,0x69,0x6c,0x64,0x00,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x48,0x00,0x00,0x00,0x06,0x00,0x00,0x00,
    0x0b,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x0b,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x38,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x07,0x00,0x00,0x00,
    0x63,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x44,0x69,0x76,0x69,0x64,0x65,0x72,0x00,0x18,0x00,0x00,0x00,0x02,0x00,0x00,0x00,
    0x0c,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x48,0x00,0x00,0x00,0x06,0x00,0x00,0x00,
    0x0d,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x08,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x38,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x04,0x00,0x00,0x00,
    0x64,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x43,0x61,0x72,0x64,0x00,0x00,0x00,0x00,0x50,0x00,0x00,0x00,0x08,0x00,0x00,0x00,
    0x0e,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x48,0x00,0x00,0x00,0x04,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x63,0x68,0x69,0x6c,0x64,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x48,0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x0f,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x04,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x0b,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x38,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x40,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x65,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x44,0x69,0x76,0x69,0x64,0x65,0x72,0x00,
    0x18,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
};

static void feed_message(const char *message) {
    harness_feed(&protocol, (const uint8_t *)message, (uint32_t)strlen(message), &capture);
}

static void outbox_rotation_matches_main(ctest_t *test) {
    static const char first[] = SURFACE "{\"id\":\"root\",\"component\":\"Modal\",\"trigger\":\"t\",\"weight\":2,\"content\":\"c\"},"
                                        "{\"id\":\"t\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"A\",\"child\":\"c\"}]},"
                                        "{\"id\":\"c\",\"component\":\"Divider\"}]}}\n";
    static const char second[] = "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
                                 "{\"id\":\"d\",\"component\":\"Card\",\"child\":\"c\"},{\"id\":\"e\",\"component\":\"Divider\"}]}}\n";
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    feed_message(first);
    CHECK_EQ_U64(test, capture.records_used % records_align, 0);
    feed_message(second);
    CHECK_EQ_U64(test, capture.records_used % records_align, 0);
    harness_finish(&protocol, &capture);
    CHECK_EQ_U64(test, capture.records_used, sizeof main_outbox_bytes);
    CHECK_EQ_U64(test, capture.records_used % records_align, 0);
    CHECK(test, memcmp(harness_records(&capture), main_outbox_bytes, sizeof main_outbox_bytes) == 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK_EQ_U64(test, capture.json_used, 0);
}

static void outbox_full_in_component_sends_nothing(ctest_t *test) {
    static const char create_only[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\"}}\n";
    ProtocolConfig config = protocol_config_default();
    input_start();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[");
    for (uint32_t i = 0; i < 120; i++) {
        input_put(i == 0 ? "{\"id\":\"c" : ",{\"id\":\"c");
        input_number(i);
        input_put("\",\"component\":\"Text\",\"text\":\"");
        input_repeat("x", 1000);
        input_put("\"}");
    }
    input_put("]}}\n");
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    feed_message(create_only);
    uint32_t before = capture.records_used;
    CHECK_EQ_U64(test, before % records_align, 0);
    feed_message(input_text());
    harness_finish(&protocol, &capture);
    CHECK_EQ_U64(test, capture.records_used, before + 48);
    CHECK_EQ_U64(test, capture.records_used % records_align, 0);
    CHECK(test, strstr(harness_describe(&capture), "commit 0\nerror 0 1\n") != NULL);
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK(test, capture_has(&capture, "One message becomes at most 114688 bytes of records"));
}

CTEST_SUITE("catalog",
            {"outbox_rotation_matches_main", outbox_rotation_matches_main},
            {"outbox_full_in_component_sends_nothing", outbox_full_in_component_sends_nothing},
            {"catalogs_validate", catalogs_validate},
            {"cycles_pass_when_allowed", cycles_pass_when_allowed},
            {"catalog_records_carry_size_hints", catalog_records_carry_size_hints},
            {"basic_is_registered_by_default", basic_is_registered_by_default},
            {"properties_get_their_slots", properties_get_their_slots},
            {"schemas_are_checked", schemas_are_checked},
            {"strict_mode_closes_schemas", strict_mode_closes_schemas},
            {"a_misspelt_property_is_told_and_left_out", a_misspelt_property_is_told_and_left_out},
            {"a_misspelt_property_is_told_once", a_misspelt_property_is_told_once},
            {"a_new_surface_is_told_again", a_new_surface_is_told_again},
            {"a_misspelt_required_property_is_refused", a_misspelt_required_property_is_refused},
            {"calls_resolve_functions", calls_resolve_functions},
            {"calls_are_checked", calls_are_checked},
            {"call_names_are_identifiers", call_names_are_identifiers},
            {"unknown_functions_in_strict_mode", unknown_functions_in_strict_mode},
            {"calls_resolve_in_either_key_order", calls_resolve_in_either_key_order},
            {"calls_are_checked_when_the_catalog_comes_last", calls_are_checked_when_the_catalog_comes_last},
            {"calls_need_a_default_catalog", calls_need_a_default_catalog},
            {"legacy_envelope_keys", legacy_envelope_keys},
            {"templates_need_a_path", templates_need_a_path},
            {"catalog_records_carry_the_hash", catalog_records_carry_the_hash},
            {"tabs_send_one_child_per_tab", tabs_send_one_child_per_tab},
            {"modal_children_keep_json_order", modal_children_keep_json_order},
            {"tab_children_are_edges", tab_children_are_edges},
            {"pointer_named_properties_stay_properties", pointer_named_properties_stay_properties})
