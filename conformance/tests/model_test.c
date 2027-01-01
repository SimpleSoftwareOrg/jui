#include <string.h>

#include "conformance/tests/model/model.h"
#include "ctest/ctest.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Model model;

static const char basic_strings[] = "Text\000Column\000List";
static const CatalogType basic_types[] = {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {5, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {12, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
static const ProtocolCatalog basic = {"basic", "1.0", basic_strings, NULL, basic_types, NULL, NULL, 3, 0, catalog_open_functions, NULL, 0, NULL, NULL, NULL,
                                      NULL, NULL, 0};
static const ProtocolCatalog *const basic_list[] = {&basic};

static void drain(void) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&protocol, &length);
    (void)model_fold(&model, records, length);
    protocol_records_drained(&protocol, length);
    (void)protocol_json(&protocol, &length);
    protocol_json_drained(&protocol, length);
}

static void feed(const char *text) {
    (void)protocol_feed(&protocol, (const uint8_t *)text, (uint32_t)strlen(text));
    protocol_finish(&protocol);
    drain();
}

static void open_both(void) {
    ProtocolConfig config = {false, basic_list, 1};
    model_open(&model);
    protocol_open(&protocol, &config);
    drain();
}

static bool component_is(const char *surface_id, const char *ident, const char *json) {
    uint32_t surface = model_surface(&model, vtree_cstring(surface_id));
    uint32_t node = model_component(&model, surface, vtree_cstring(ident));
    uint32_t wanted = vtree_parse(&model.tree, (const uint8_t *)json, (uint32_t)strlen(json));
    return node != 0 && wanted != 0 && vtree_equal(&model.tree, node, wanted);
}

static bool data_is(const char *surface_id, const char *pointer, const char *json) {
    uint32_t surface = model_surface(&model, vtree_cstring(surface_id));
    uint32_t node = 0;
    (void)model_data(&model, surface, vtree_cstring(pointer), &node);
    uint32_t wanted = vtree_parse(&model.tree, (const uint8_t *)json, (uint32_t)strlen(json));
    return wanted != 0 && vtree_equal(&model.tree, node, wanted);
}

static const char create_input[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"catalogId\":\"basic\",\"sendDataModel\":true,"
    "\"dataModel\":{\"user\":{\"name\":\"Ann\"},\"items\":[1,2]},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"title\",\"later\"]},"
    "{\"id\":\"title\",\"component\":\"Text\",\"text\":{\"@path\":\"/user/name\"},\"size\":2,\"bold\":true,"
    "\"style\":{\"weight\":[1,\"a\"]},\"label\":{\"@call\":\"upper\",\"args\":{\"value\":\"x\"},\"catalogId\":\"basic\"}},"
    "{\"id\":\"list\",\"component\":\"List\",\"children\":{\"componentId\":\"row\",\"path\":\"/items\"},"
    "\"position\":{\"@call\":\"@index\",\"args\":{\"offset\":1}}}]}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":["
    "{\"id\":\"later\",\"component\":\"Text\",\"text\":\"Hi\"},{\"id\":\"row\",\"component\":\"Text\",\"text\":\"r\"}]}}\n";

static void components_fold_back_to_json(ctest_t *test) {
    open_both();
    feed(create_input);
    CHECK_EQ_U64(test, model.messages, 2);
    CHECK_EQ_U64(test, model.refused, 0);
    CHECK(test, model.send_data_model[model_surface(&model, vtree_cstring("main"))]);
    CHECK(test, component_is("main", "root", "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"title\",\"later\"]}"));
    CHECK(test, component_is("main", "title",
                             "{\"id\":\"title\",\"component\":\"Text\",\"text\":{\"@path\":\"/user/name\"},\"size\":2,\"bold\":true,"
                             "\"style\":{\"weight\":[1,\"a\"]},\"label\":{\"@call\":\"upper\",\"args\":{\"value\":\"x\"},"
                             "\"catalogId\":\"basic\"}}"));
    CHECK(test, component_is("main", "list",
                             "{\"id\":\"list\",\"component\":\"List\",\"children\":{\"componentId\":\"row\",\"path\":\"/items\"},"
                             "\"position\":{\"@call\":\"@index\",\"args\":{\"offset\":1}}}"));
    CHECK_EQ_U64(test, model_component_count(&model, model_surface(&model, vtree_cstring("main"))), 5);
}

static void data_writes_and_deletes(ctest_t *test) {
    open_both();
    feed(create_input);
    CHECK(test, data_is("main", "/", "{\"user\":{\"name\":\"Ann\"},\"items\":[1,2]}"));
    feed("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/items/3\",\"value\":{\"a\":\"b\"}}}\n"
         "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/user/name\",\"value\":null}}\n"
         "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/x~1y\",\"value\":true}}\n");
    CHECK_EQ_U64(test, model.refused, 0);
    CHECK(test, data_is("main", "/", "{\"user\":{},\"items\":[1,2,null,{\"a\":\"b\"}],\"x/y\":true}"));
    CHECK(test, data_is("main", "/items/3/a", "\"b\""));
    uint32_t node = 0;
    CHECK_EQ_U64(test, model_data(&model, 0, vtree_cstring("/__proto__/x"), &node), model_forbidden);
    CHECK_EQ_U64(test, model_data(&model, 0, vtree_cstring("/missing"), &node), model_absent);
}

static void deleting_a_surface_drops_everything(ctest_t *test) {
    open_both();
    feed(create_input);
    feed("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"main\"}}\n");
    CHECK_EQ_U64(test, model_surface(&model, vtree_cstring("main")), RECORDS_NONE);
    CHECK_EQ_U64(test, model_component_count(&model, 0), 0);
    CHECK_EQ_U64(test, model.refused, 0);
}

static void bad_records_are_refused(ctest_t *test) {
    static uint64_t words[4] = {0, 0, 0, 0};
    open_both();
    words[0] = 32;
    CHECK_EQ_U64(test, model_fold(&model, (const uint8_t *)words, sizeof words), 0);
    CHECK_EQ_U64(test, model.refused, 1);
}

static const char tabs_input[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":"
    "\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"A\",\"child\":\"a\"},{\"title\":\"B\",\"child\":\"b\"}]},"
    "{\"id\":\"a\",\"component\":\"Text\",\"text\":\"1\"},{\"id\":\"b\",\"component\":\"Text\",\"text\":\"2\"}]}}\n";

static void tab_children_fold_into_their_property(ctest_t *test) {
    ProtocolConfig config = protocol_config_default();
    model_open(&model);
    protocol_open(&protocol, &config);
    drain();
    feed(tabs_input);
    CHECK_EQ_U64(test, model.messages, 1);
    CHECK_EQ_U64(test, model.refused, 0);
    CHECK(test, component_is("s", "root",
                             "{\"id\":\"root\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"A\",\"child\":\"a\"},"
                             "{\"title\":\"B\",\"child\":\"b\"}]}"));
}

#define EVENT_ACTION "{\"event\":{\"name\":\"go\",\"context\":{\"who\":{\"@path\":\"/user/name\"}}}}"
#define CALL_ACTION "{\"functionCall\":{\"@call\":\"openUrl\",\"args\":{\"url\":\"x\"}}}"

static void actions_fold_back_wrapped(ctest_t *test) {
    open_both();
    feed("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"catalogId\":\"basic\",\"components\":["
         "{\"id\":\"root\",\"component\":\"Text\",\"action\":" EVENT_ACTION "},"
         "{\"id\":\"link\",\"component\":\"Text\",\"action\":" CALL_ACTION "}]}}\n");
    CHECK_EQ_U64(test, model.refused, 0);
    CHECK(test, component_is("main", "root", "{\"id\":\"root\",\"component\":\"Text\",\"action\":" EVENT_ACTION "}"));
    CHECK(test, component_is("main", "link", "{\"id\":\"link\",\"component\":\"Text\",\"action\":{\"functionCall\":{\"@call\":\"openUrl\","
                                             "\"args\":{\"url\":\"x\"},\"catalogId\":\"basic\"}}}"));
}

#define ATTRIBUTES "{\"label\":{\"@path\":\"/name\"},\"description\":\"More\",\"live\":\"assertive\",\"hidden\":false}"

static void accessibility_folds_into_its_envelope(ctest_t *test) {
    open_both();
    feed("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"catalogId\":\"basic\",\"components\":["
         "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":" ATTRIBUTES "}]}}\n");
    CHECK_EQ_U64(test, model.refused, 0);
    CHECK(test, component_is("main", "root", "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":" ATTRIBUTES "}"));
    feed("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":["
         "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":{\"live\":\"off\"}}]}}\n");
    CHECK(test, component_is("main", "root", "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Hi\",\"@accessibility\":{\"live\":\"off\"}}"));
}

static bool node_is(uint32_t node, const char *json) {
    uint32_t wanted = vtree_parse(&model.tree, (const uint8_t *)json, (uint32_t)strlen(json));
    return node != 0 && wanted != 0 && vtree_equal(&model.tree, node, wanted);
}

static void metadata_and_calls_fold(ctest_t *test) {
    open_both();
    feed("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"m\",\"catalogId\":\"basic\","
         "\"metadata\":{\"extensions\":{\"trace\":\"t1\"}}}}\n"
         "{\"version\":\"1.0\",\"callRendererFunction\":{\"functionCallId\":\"c1\",\"surfaceId\":\"m\","
         "\"callFunction\":{\"@call\":\"upper\",\"args\":{\"value\":{\"@path\":\"/a\"}},\"catalogId\":\"basic\"}}}\n");
    CHECK_EQ_U64(test, model.refused, 0);
    CHECK(test, node_is(model.metadata[model_surface(&model, vtree_cstring("m"))], "{\"extensions\":{\"trace\":\"t1\"}}"));
    CHECK(test, node_is(model.calls, "[{\"functionCallId\":\"c1\",\"surfaceId\":\"m\",\"callFunction\":{\"@call\":\"upper\","
                                     "\"args\":{\"value\":{\"@path\":\"/a\"}},\"catalogId\":\"basic\"}}]"));
    feed("{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"m\"}}\n");
    CHECK_EQ_U64(test, model_surface(&model, vtree_cstring("m")), RECORDS_NONE);
}

static uint64_t result_words[64];

static void result_folds(const char *call_id, uint32_t code) {
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)result_words, sizeof result_words, 1);
    RecordsFunctionResult *result = records_writer_start(&writer, records_kind_function_result, 0);
    if (result != NULL) {
        result->code = code;
        result->call_id = records_writer_tail(&writer, call_id, (uint32_t)strlen(call_id));
        result->message = records_writer_tail(&writer, "no", 2);
    }
    (void)model_fold(&model, (const uint8_t *)result_words, records_writer_finish(&writer));
}

static void agent_results_fold(ctest_t *test) {
    open_both();
    feed("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"m\",\"catalogId\":\"basic\"}}\n");
    result_folds("a1", records_code_expression_error);
    CHECK_EQ_U64(test, model.refused, 0);
    CHECK(test, node_is(model.results, "[{\"functionCallId\":\"a1\",\"error\":{\"code\":\"EXPRESSION_ERROR\",\"message\":\"no\"}}]"));
    result_folds("a2", 0);
    result_folds("a3", records_code_count);
    CHECK_EQ_U64(test, model.refused, 2);
}

CTEST_SUITE("conformance_model",
            {"metadata_and_calls_fold", metadata_and_calls_fold},
            {"agent_results_fold", agent_results_fold},
            {"components_fold_back_to_json", components_fold_back_to_json},
            {"data_writes_and_deletes", data_writes_and_deletes},
            {"deleting_a_surface_drops_everything", deleting_a_surface_drops_everything},
            {"bad_records_are_refused", bad_records_are_refused},
            {"tab_children_fold_into_their_property", tab_children_fold_into_their_property},
            {"actions_fold_back_wrapped", actions_fold_back_wrapped},
            {"accessibility_folds_into_its_envelope", accessibility_folds_into_its_envelope})
