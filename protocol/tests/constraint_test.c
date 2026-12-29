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
#define ROOT "root (Pick): "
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
    refused(test, "\"weight\":0", "/components/0/weight", ROOT "\\\"weight\\\" is 0; at least 1\"");
    refused(test, "\"weight\":10", "/components/0/weight", ROOT "\\\"weight\\\" is 10; less than 10\"");
    refused(test, "\"weight\":0.5", "/components/0/weight", ROOT "\\\"weight\\\" is 0.5; at least 1\"");
    run_pick("\"weight\":9.5");
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void objects_keep_their_members(ctest_t *test) {
    refused(test, "\"choice\":{\"label\":\"A\"}", "/components/0/choice/value", ROOT "\\\"choice/value\\\" is missing\"");
    refused(test, "\"choice\":{\"label\":\"A\",\"value\":\"a\",\"extra\":true}", "/components/0/choice/extra",
            ROOT "\\\"choice/extra\\\" is unknown; one of label, value\"");
    refused(test, "\"choice\":{\"label\":\"A\",\"value\":2}", "/components/0/choice/value", ROOT "\\\"choice/value\\\" is 2; a string\"");
}

static void array_items_keep_their_members(ctest_t *test) {
    refused(test, "\"options\":[{\"label\":\"A\",\"value\":\"a\"},{\"label\":\"B\"}]", "/components/0/options/1/value",
            ROOT "\\\"options/1/value\\\" is missing\"");
    refused(test, "\"options\":[{\"label\":\"A\",\"value\":\"a\",\"rank\":-1}]", "/components/0/options/0/rank",
            ROOT "\\\"options/0/rank\\\" is -1; at least 0\"");
    refused(test, "\"options\":[\"A\"]", "/components/0/options/0", ROOT "\\\"options/0\\\" is \\\"A\\\"; an object with label, value, rank\"");
    refused(test, "\"options\":[[1]]", "/components/0/options/0", ROOT "\\\"options/0\\\" is a list; an object with label, value, rank\"");
    refused(test, "\"options\":[{\"label\":[],\"value\":\"a\"}]", "/components/0/options/0/label", ROOT "\\\"options/0/label\\\" is a list; a string\"");
}

static void several_findings_come_in_one_answer(ctest_t *test) {
    refused(test, "\"weight\":0,\"choice\":{}", "/components/0",
            ROOT "\\\"weight\\\" is 0; at least 1; \\\"choice/label\\\" is missing; \\\"choice/value\\\" is missing\"");
}

#define FORTY "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"

static void only_a_short_value_is_quoted(ctest_t *test) {
    refused(test, "\"weight\":\"" FORTY "aaaaaa\u00e4\"", "/components/0/weight", ROOT "\\\"weight\\\" is \\\"" FORTY "aaaaaa\u00e4\\\"; a number\"");
    refused(test, "\"weight\":\"" FORTY "aaaaaaa\u00e4\"", "/components/0/weight", ROOT "\\\"weight\\\" is a string; a number\"");
}

#define SECRET "{\"id\":\"root\",\"component\":\"TextField\",\"label\":\"PIN\",\"variant\":\"obscured\",\"value\":"

static void what_a_person_may_have_typed_is_never_quoted(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, SURFACE SECRET "4711}]}}\n" SURFACE SECRET "[\"4711\"]}]}}\n" SURFACE SECRET "{\"pin\":\"4711\"}}]}}\n", 0, &capture);
    CHECK(test, capture_has(&capture, "\"message\":\"root (TextField): \\\"value\\\" is a number; a string or {\\\"@path\\\"}\""));
    CHECK(test, capture_has(&capture, "\"message\":\"root (TextField): \\\"value\\\" is a list; a string or {\\\"@path\\\"}\""));
    CHECK(test, capture_has(&capture, "\"message\":\"root (TextField): \\\"value\\\" is an object; a string or {\\\"@path\\\"}\""));
    CHECK(test, !capture_has(&capture, "4711"));
    CHECK_EQ_U64(test, protocol.errors, 3);
}

static const char wide_strings[] = "Wide\000mode";
static const uint16_t wide_names[200] = {0};
static const CatalogType wide_types[] = {{0, catalog_type_declared | catalog_type_closed, 0, 1, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty wide_properties[] = {{5, catalog_kind_enum, 0, 0, 200, 0}};
static const ProtocolCatalog wide = {"wide", "1.0", wide_strings, wide_names, wide_types, wide_properties, NULL, 1, 0, catalog_open_functions,
                                     NULL, 0, NULL, NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const wide_list[] = {&wide};

static void open_wide(void) {
    harness_open(&protocol, false, wide_list, 1);
    harness_reset(&capture);
    input_start();
    input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"wide\",\"components\":[{\"id\":\"root\",\"component\":\"Wide\"");
}

static void a_list_that_is_cut_says_so(ctest_t *test) {
    open_wide();
    input_put(",\"mode\":\"none\"}]}}\n");
    harness_run(&protocol, input_text(), 0, &capture);
    CHECK(test, capture_has(&capture, "root (Wide): \\\"mode\\\" is \\\"none\\\"; one of Wide, Wide, "));
    CHECK(test, capture_has(&capture, "Wide, Wide, ...\"}}"));
}

static void findings_that_do_not_fit_are_counted(ctest_t *test) {
    open_wide();
    for (uint32_t i = 100; i < 160; i++) {
        input_put(",\"k");
        input_number(i);
        input_put("\":1");
    }
    input_put("}]}}\n");
    harness_run(&protocol, input_text(), 0, &capture);
    CHECK(test, capture_has(&capture, "root (Wide): \\\"k100\\\" is unknown; one of mode; \\\"k101\\\" is unknown"));
    CHECK(test, capture_has(&capture, "\\\"k129\\\" is unknown; one of mode; \\\"k130\\\" is unknown; one of ...; and 29 more\"}}"));
}

static void basic_options_keep_their_members(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, false, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol,
                SURFACE "{\"id\":\"root\",\"component\":\"ChoicePicker\",\"value\":[],\"options\":[{\"label\":\"A\"}]}]}}\n" SURFACE
                        "{\"id\":\"root\",\"component\":\"Slider\",\"value\":1,\"max\":5,\"steps\":0}]}}\n",
                0, &capture);
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/options/0/value\",\"message\":\"root (ChoicePicker): \\\"options/0/value\\\" is missing\""));
    CHECK(test, capture_has(&capture, "\"path\":\"/components/0/steps\",\"message\":\"root (Slider): \\\"steps\\\" is 0; at least 1\""));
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

CTEST_SUITE("constraint",
            {"capabilities_list_basic_extensions", capabilities_list_basic_extensions},
            {"constraints_accept_valid_values", constraints_accept_valid_values},
            {"numbers_keep_their_bounds", numbers_keep_their_bounds},
            {"objects_keep_their_members", objects_keep_their_members},
            {"array_items_keep_their_members", array_items_keep_their_members},
            {"several_findings_come_in_one_answer", several_findings_come_in_one_answer},
            {"only_a_short_value_is_quoted", only_a_short_value_is_quoted},
            {"what_a_person_may_have_typed_is_never_quoted", what_a_person_may_have_typed_is_never_quoted},
            {"a_list_that_is_cut_says_so", a_list_that_is_cut_says_so},
            {"findings_that_do_not_fit_are_counted", findings_that_do_not_fit_are_counted},
            {"basic_options_keep_their_members", basic_options_keep_their_members},
            {"a_refused_list_says_how_many_entries_fit", a_refused_list_says_how_many_entries_fit},
            {"only_a_list_that_takes_a_path_is_told_to_bind", only_a_list_that_takes_a_path_is_told_to_bind})
