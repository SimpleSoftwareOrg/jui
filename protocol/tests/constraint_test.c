#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

static const char pick_strings[] = "Pick\000weight\000choice\000options\000label\000value\000rank";
static const CatalogType pick_types[] = {{0, catalog_type_declared, 0, 4, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty pick_properties[] = {
    {5, catalog_kind_number, 0, 0, 0, 0},
    {12, catalog_kind_object, catalog_property_closed | catalog_property_members, 4, 2, 1},
    {19, catalog_kind_array, catalog_property_members, 4, 3, 2},
    {27, catalog_kind_string, 0, 0, 0, 3},
    {27, catalog_kind_string, catalog_property_required, 0, 0, catalog_slot_none},
    {33, catalog_kind_string, catalog_property_required, 0, 0, catalog_slot_none},
    {39, catalog_kind_number, 0, 0, 0, catalog_slot_none},
};
static const CatalogBound pick_bounds[] = {{0, catalog_bound_minimum | catalog_bound_maximum | catalog_bound_exclusive_maximum, 1.0, 10.0},
                                           {6, catalog_bound_minimum, 0.0, 0.0}};
static const ProtocolCatalog pick = {"pick", "1.0", pick_strings, NULL, pick_types, pick_properties, NULL, 1, 0, catalog_open_functions,
                                     NULL, 0, NULL, NULL, NULL, NULL, pick_bounds, 2};
static const ProtocolCatalog *const pick_list[] = {&pick};

#define PICK "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"pick\",\"components\":[{\"id\":\"root\",\"component\":\"Pick\","
#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define SURFACE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\",\"components\":["

static void run_pick(const char *properties) {
    harness_open(&protocol, false, pick_list, 1);
    harness_reset(&capture);
    input_start();
    input_put(PICK);
    input_put(properties);
    input_put("}]}}\n");
    harness_run(&protocol, input_text(), 0, &capture);
}

static void refused(ctest_t *test, const char *properties, const char *path, const char *message) {
    char needle[256];
    run_pick(properties);
    needle[0] = 0;
    strcat(needle, "\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"");
    strcat(needle, path);
    strcat(needle, "\",\"message\":\"");
    strcat(needle, message);
    CHECK(test, capture_has(&capture, needle));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static void constraints_accept_valid_values(ctest_t *test) {
    run_pick("\"weight\":3,\"choice\":{\"label\":\"A\",\"value\":\"a\"},\"options\":[{\"label\":\"A\",\"value\":\"a\",\"rank\":0},"
             "{\"value\":\"b\",\"label\":\"B\",\"extra\":true}],\"label\":\"x\"");
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK_EQ_U64(test, capture.json_used, 0);
    run_pick("\"weight\":1,\"options\":[]");
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void numbers_keep_their_bounds(ctest_t *test) {
    refused(test, "\"weight\":0", "/components/0/weight", "Number is below the schema minimum");
    refused(test, "\"weight\":10", "/components/0/weight", "Number is above the schema maximum");
    refused(test, "\"weight\":0.5", "/components/0/weight", "Number is below the schema minimum");
    run_pick("\"weight\":9.5");
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void objects_keep_their_members(ctest_t *test) {
    refused(test, "\"choice\":{\"label\":\"A\"}", "/components/0/choice/value", "Property is missing a required member");
    refused(test, "\"choice\":{\"label\":\"A\",\"value\":\"a\",\"extra\":true}", "/components/0/choice/extra",
            "Unknown member for the property schema");
    refused(test, "\"choice\":{\"label\":\"A\",\"value\":2}", "/components/0/choice/value", "Property member does not match its schema");
}

static void array_items_keep_their_members(ctest_t *test) {
    refused(test, "\"options\":[{\"label\":\"A\",\"value\":\"a\"},{\"label\":\"B\"}]", "/components/0/options/1/value",
            "Property is missing a required member");
    refused(test, "\"options\":[{\"label\":\"A\",\"value\":\"a\",\"rank\":-1}]", "/components/0/options/0/rank",
            "Number is below the schema minimum");
    refused(test, "\"options\":[\"A\"]", "/components/0/options/0", "Property value does not match its schema");
    refused(test, "\"options\":[{\"label\":[],\"value\":\"a\"}]", "/components/0/options/0/label", "Property member does not match its schema");
}

static void several_findings_name_the_component(ctest_t *test) {
    refused(test, "\"weight\":0,\"choice\":{}", "/components/0", "Component does not match its schema");
}

static void basic_options_keep_their_members(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol,
                SURFACE "{\"id\":\"root\",\"component\":\"ChoicePicker\",\"value\":[],\"options\":[{\"label\":\"A\"}]}]}}\n" SURFACE
                        "{\"id\":\"root\",\"component\":\"Slider\",\"value\":1,\"max\":5,\"steps\":0}]}}\n",
                0, &capture);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/options/0/value\",\"message\":\"Property is missing a required member\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/steps\",\"message\":\"Number is below the schema minimum\""));
    CHECK_EQ_U64(test, protocol.errors, 2);
}

typedef struct {
    const char *before;
    const char *entry;
    const char *after;
    uint32_t count;
} LongList;

static void put_list(const LongList *list) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    input_start();
    input_put(SURFACE "{\"id\":\"root\",");
    input_put(list->before);
    input_put(":[");
    input_put(list->entry);
    for (uint32_t i = 1; i < list->count; i++) {
        input_put(",");
        input_put(list->entry);
    }
    input_put("]");
    input_put(list->after);
    input_put("}]}}\n");
    harness_run(&protocol, input_text(), 0, &capture);
}

#define PICKER "\"component\":\"ChoicePicker\""
#define OPTION "{\"label\":\"A\",\"value\":\"a\"}"
#define TOO_LONG "16 KiB of text; the list has "

static void a_refused_list_says_how_many_entries_fit(ctest_t *test) {
    put_list(&(LongList){PICKER ",\"value\":[],\"options\"", OPTION, "", 51});
    CHECK_EQ_U64(test, protocol.errors, 0);
    put_list(&(LongList){PICKER ",\"value\":[],\"options\"", OPTION, "", 52});
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/options\""));
    CHECK(test, capture_has(&capture, TOO_LONG "52 entries, 51 fit\"}}"));
    put_list(&(LongList){PICKER ",\"options\"", "[[1]]", "", 200});
    CHECK(test, capture_has(&capture, TOO_LONG "200 entries, 85 fit\"}}"));
}

static void only_a_list_that_takes_a_path_is_told_to_bind(ctest_t *test) {
    put_list(&(LongList){PICKER ",\"value\"", "\"a\"", "", 256});
    CHECK(test, capture_has(&capture, TOO_LONG "256 entries, 255 fit; put a longer list in the data model and bind it with @path\"}}"));
    put_list(&(LongList){"\"options\"", OPTION, "," PICKER, 52});
    CHECK(test, capture_has(&capture, TOO_LONG "52 entries, 51 fit\"}}"));
}

CTEST_SUITE("constraint",
            {"constraints_accept_valid_values", constraints_accept_valid_values},
            {"numbers_keep_their_bounds", numbers_keep_their_bounds},
            {"objects_keep_their_members", objects_keep_their_members},
            {"array_items_keep_their_members", array_items_keep_their_members},
            {"several_findings_name_the_component", several_findings_name_the_component},
            {"basic_options_keep_their_members", basic_options_keep_their_members},
            {"a_refused_list_says_how_many_entries_fit", a_refused_list_says_how_many_entries_fit},
            {"only_a_list_that_takes_a_path_is_told_to_bind", only_a_list_that_takes_a_path_is_told_to_bind})
