#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

static const char basic_strings[] = "Text\000Button\000Column\000text";
static const CatalogType basic_types[] = {{0, catalog_type_declared, 0, 1, 0, 0, 0, 0}, {5, 0, 0, 0, 0, 0, 0, 0}, {12, 0, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty basic_properties[] = {{19, catalog_kind_any, catalog_property_required, 0, 0}};
static const ProtocolCatalog basic = {"basic", "1.0", basic_strings, NULL, basic_types, basic_properties, NULL, 3, 0, catalog_open_functions};
static const ProtocolCatalog *const basic_list[] = {&basic};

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

static void tokenizer_caps(ctest_t *test) {
    start_built();
    input_put("{\"version\":\"1.0\",\"x\":");
    input_repeat("[", 128);
    input_put("\n");
    expect_refusal(test, "\"RECURSION_LIMIT_EXCEEDED\",\"path\":\"/0/0");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"value\":\"");
    input_repeat("a", 8193);
    input_put("\"}}\n");
    expect_refusal(test, "\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/value\",\"message\":\"Malformed JSON");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"value\":");
    input_repeat("1", 65);
    input_put("}}\n");
    expect_refusal(test, "\"path\":\"/value\",\"message\":\"Malformed JSON");
}

static void identifier_caps(ctest_t *test) {
    start_built();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"");
    input_repeat("a", 256);
    input_put("\",\"component\":\"T\"}]}}\n");
    expect_refusal(test, "\"path\":\"/components/0/id\",\"message\":\"Identifier exceeds the atom caps\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"p\",\"component\":\"T\",\"");
    input_repeat("k", 256);
    input_put("\":1}]}}\n");
    expect_refusal(test, "\"message\":\"Property key exceeds the atom caps\"");
}

static void surface_cap(ctest_t *test) {
    start_built();
    for (uint32_t i = 0; i < 16; i++) {
        input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"x");
        input_number(i);
        input_put("\"}}\n");
    }
    run(false, input_text(), &capture);
    CHECK(test, capture_has(&capture, "\"surfaceId\":\"x15\",\"path\":\"/surfaceId\",\"message\":\"Surface cap reached\""));
    CHECK_EQ_U64(test, capture.json_used, strlen("{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":"
                                                  "\"x15\",\"path\":\"/surfaceId\",\"message\":\"Surface cap reached\"}}\n"));
}

static void property_caps(ctest_t *test) {
    start_built();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"p\",\"component\":\"T\"");
    for (uint32_t i = 0; i < 257; i++) {
        input_put(",\"k");
        input_number(i);
        input_put("\":1");
    }
    input_put("}]}}\n");
    expect_refusal(test, "\"path\":\"/components/0/k256\",\"message\":\"Component property cap reached\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"p\",\"component\":\"T\",\"v\":[");
    input_repeat("1,", 255);
    input_put("1]}]}}\n");
    expect_refusal(test, "\"path\":\"/components/0/v\",\"message\":\"Property value exceeds the program caps\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"p\",\"component\":\"T\",\"a\":1,\"a\":2}]}}\n");
    expect_refusal(test, "\"path\":\"/components/0/a\",\"message\":\"Duplicate component property\"");
}

static void catalog_cap(ctest_t *test) {
    start_built();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[");
    for (uint32_t i = 0; i < 8; i++) {
        input_put(i == 0 ? "" : ",");
        input_put("{\"id\":\"p");
        input_number(i);
        input_put("\",\"component\":\"T\",\"@catalogId\":\"c");
        input_number(i);
        input_put("\"}");
    }
    input_put("]}}\n");
    expect_refusal(test, "\"path\":\"/components/7/@catalogId\",\"message\":\"Catalog cap reached\"");
}

static void outbox_cap(ctest_t *test) {
    start_built();
    input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[");
    for (uint32_t i = 0; i < 15; i++) {
        input_put(i == 0 ? "{\"id\":\"p" : ",{\"id\":\"p");
        input_number(i);
        input_put("\",\"component\":\"T\",\"t\":\"");
        input_repeat("x", 8000);
        input_put("\"}");
    }
    input_put("]}}\n");
    expect_refusal(test, "\"path\":\"/components/14/t\",\"message\":\"Message exceeds the record outbox\"");
}

static void data_caps(ctest_t *test) {
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"value\":[");
    input_repeat("1,", 4096);
    input_put("1]}}\n");
    expect_refusal(test, "\"DATA_ERROR\",\"surfaceId\":\"s\",\"path\":\"/value/4094\",\"message\":\"Data model node cap reached\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"value\":[");
    for (uint32_t i = 0; i < 13; i++) {
        input_put(i == 0 ? "\"" : ",\"");
        input_repeat("x", 8000);
        input_put("\"");
    }
    input_put("]}}\n");
    expect_refusal(test, "\"path\":\"/value/12\",\"message\":\"Data model arena cap reached\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/");
    input_repeat("a", 512);
    input_put("\",\"value\":1}}\n");
    expect_refusal(test, "\"path\":\"/path\",\"message\":\"Path exceeds the path cap\"");
}

static void data_path_rules(ctest_t *test) {
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/l/4096\",\"value\":1}}\n");
    expect_refusal(test, "\"message\":\"List index exceeds the list index cap\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/__proto__\",\"value\":1}}\n");
    expect_refusal(test, "\"message\":\"Forbidden path segment\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a~2\",\"value\":1}}\n");
    expect_refusal(test, "\"message\":\"path must be a JSON Pointer\"");
    start_built();
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a\",\"value\":\"t\"}}\n");
    input_put("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a/b\",\"value\":1}}\n");
    run(false, input_text(), &capture);
    CHECK(test, capture_has(&capture, "\"message\":\"Cannot set path through a primitive value\""));
}

static void component_rules(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"id\":\"1p\",\"component\":\"T\"}", "/components/0/id\",\"message\":\"Component id must be a UAX #31 identifier"},
        {"{\"id\":\"p\",\"component\":\"Surface\"}", "/components/0/component\",\"message\":\"Surface cannot be sent"},
        {"{\"component\":\"T\"}", "/components/0/id\",\"message\":\"Component is missing id"},
        {"{\"id\":\"p\"}", "/components/0/component\",\"message\":\"Component is missing component"},
        {"{\"id\":\"p\",\"component\":\"T\",\"@bad\":1}", "INVALID_RESERVED_KEY\",\"surfaceId\":\"s\",\"path\":\"/components/0/@bad"},
        {"{\"id\":\"p\",\"component\":\"T\",\"v\":{\"@bad\":1}}", "INVALID_RESERVED_KEY\",\"surfaceId\":\"s\",\"path\":\"/components/0/v/@bad"},
        {"{\"id\":\"p\",\"component\":\"T\",\"v\":{\"@path\":1}}", "\"message\":\"@path must be a string"},
        {"{\"id\":\"p\",\"component\":\"T\",\"v\":{\"@call\":\"f\",\"args\":[]}}", "\"message\":\"args must be an object"},
        {"{\"id\":\"p\",\"component\":\"T\",\"v\":{\"@call\":\"@index\",\"args\":{\"x\":1}}}", "\"message\":\"@index only takes an offset"},
        {"{\"id\":\"p\",\"id\":\"q\",\"component\":\"T\"}", "\"message\":\"Duplicate component field"},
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

static void catalogs_validate(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"id\":\"p\",\"component\":\"Image\"}", "\"message\":\"Unknown component type for the catalog"},
        {"{\"id\":\"p\",\"component\":\"Text\"}", "\"path\":\"/components/0/text\",\"message\":\"Component is missing a required property"},
        {"{\"id\":\"p\",\"component\":\"Text\",\"@catalogId\":\"other\"}", "CATALOG_NOT_FOUND\",\"surfaceId\":\"s\",\"path\":\"/components/0/component"},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        input_start();
        input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"basic\",\"components\":[");
        input_put(cases[i][0]);
        input_put("]}}\n");
        harness_open(&protocol, false, basic_list, 1);
        harness_reset(&capture);
        harness_run(&protocol, input_text(), 0, &capture);
        CHECK(test, capture_has(&capture, cases[i][1]));
        CHECK_EQ_STR(test, harness_describe(&capture), "hello\n");
    }
}

CTEST_SUITE("caps",
            {"tokenizer_caps", tokenizer_caps},
            {"identifier_caps", identifier_caps},
            {"surface_cap", surface_cap},
            {"property_caps", property_caps},
            {"catalog_cap", catalog_cap},
            {"outbox_cap", outbox_cap},
            {"data_caps", data_caps},
            {"data_path_rules", data_path_rules},
            {"component_rules", component_rules},
            {"catalogs_validate", catalogs_validate})
