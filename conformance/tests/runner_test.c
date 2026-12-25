#include <string.h>

#include "conformance/tests/runner/runner.h"
#include "ctest/ctest.h"

static ConformanceVerdict verdict;

static const char strings[] = "Text\000Column\000text\000Field\000Button\000child\000action\000Modal\000trigger\000content";
static const CatalogLocation locations[] = {{49, catalog_kind_component_id, 0}, {57, catalog_kind_component_id, 1}};
static const CatalogType types[] = {{0, catalog_type_declared, 0, 1, 0, 0, 0, 0, 0, 0},
                                    {5, 0, 0, 0, 0, 0, 0, 0, 0, 0},
                                    {17, catalog_type_declared | catalog_type_checkable, 0, 0, 0, 0, 0, 0, 0, 0},
                                    {23, catalog_type_declared, 1, 2, 0, 0, 0, 0, 0, 0},
                                    {43, catalog_type_declared, 3, 2, 0, 0, 0, 0, 0, 2}};
static const CatalogProperty properties[] = {{12, catalog_kind_dynamic_string, catalog_property_required, 0, 0, 0},
                                              {30, catalog_kind_component_id, catalog_property_required, 0, 0, 0},
                                              {36, catalog_kind_action, catalog_property_required, 0, 0, 0},
                                              {49, catalog_kind_component_id, catalog_property_required, 0, 0, 0},
                                              {57, catalog_kind_component_id, catalog_property_required, 0, 0, 0}};
static const ProtocolCatalog basic = {"basic", "1.0", strings, NULL, types, properties, NULL, 5, 0, catalog_open_functions,
                                      locations, 0, NULL, NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const catalogs[] = {&basic};

static const char *const create[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"basic\",\"dataModel\":{\"n\":1},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"t\"]},{\"id\":\"t\",\"component\":\"Text\",\"text\":\"hi\"}]}}",
    NULL};
static const char *const missing_text[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"basic\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Text\"}]}}",
    NULL};

static const ConformanceComponent right_components[] = {
    {"root", "{\"component\":\"Column\",\"children\":[\"t\"]}"}, {"t", "{\"component\":\"Text\",\"text\":\"hi\",\"extra\":null}"}};
static const ConformanceComponent wrong_components[] = {
    {"root", "{\"component\":\"Column\",\"children\":[\"t\"]}"}, {"t", "{\"component\":\"Text\",\"text\":\"bye\"}"}};
static const ConformanceSurface right_surface[] = {{"s", 1, 0, right_components, 2, "{\"n\":1}", NULL, false, false, NULL}};
static const ConformanceSurface wrong_surface[] = {{"s", 1, -1, wrong_components, 2, NULL, NULL, false, false, NULL}};
static const ConformanceSurface gone_surface[] = {{"other", 0, -1, NULL, -1, NULL, NULL, false, false, NULL}};
static const ConformanceError validation = {"ValidationError", "VALIDATION_FAILED", "s", NULL, NULL, NULL};
static const ConformanceError catalog = {"CatalogError", NULL, NULL, NULL, NULL, NULL};

static const ConformanceStep right_steps[] = {{create, 1, NULL, right_surface, 1, -1, NULL, 0, NULL, 0},
                                              {create, 0, NULL, gone_surface, 1, -1, NULL, 0, NULL, 0}};
static const ConformanceStep wrong_steps[] = {{create, 1, NULL, wrong_surface, 1, -1, NULL, 0, NULL, 0}};
static const ConformanceStep error_steps[] = {{missing_text, 1, &validation, NULL, 0, -1, NULL, 0, NULL, 0}};
static const ConformanceStep category_steps[] = {{missing_text, 1, &catalog, NULL, 0, -1, NULL, 0, NULL, 0}};

static const char *const labelled[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"basic\",\"dataModel\":{\"name\":\"Ann\"},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"t\"]},{\"id\":\"t\",\"component\":\"Text\",\"text\":\"hi\","
    "\"@accessibility\":{\"label\":{\"@path\":\"/name\"},\"live\":\"polite\"}}]}}",
    NULL};
static const ConformanceComponent bound_attributes[] = {{"t", "{\"@accessibility\":{\"label\":\"Ann\",\"live\":\"polite\"}}"}};
static const ConformanceComponent other_attributes[] = {{"t", "{\"@accessibility\":{\"label\":\"Bob\"}}"}};
static const ConformanceSurface bound_surface[] = {{"s", 1, -1, bound_attributes, 1, NULL, NULL, true, false, NULL}};
static const ConformanceSurface other_surface[] = {{"s", 1, -1, other_attributes, 1, NULL, NULL, true, false, NULL}};
static const ConformanceStep bound_steps[] = {{labelled, 1, NULL, bound_surface, 1, -1, NULL, 0, NULL, 0}};
static const ConformanceStep other_steps[] = {{labelled, 1, NULL, other_surface, 1, -1, NULL, 0, NULL, 0}};

static const char *const checked[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"basic\",\"dataModel\":{\"soft\":"
    "{\"valid\":false,\"message\":\"Soft.\",\"severity\":\"warning\"}},\"components\":[{\"id\":\"root\",\"component\":\"Field\","
    "\"@checks\":[{\"condition\":false,\"message\":\"No.\"},{\"condition\":{\"@path\":\"/soft\"},\"message\":\"Late.\"}]}]}}",
    NULL};
static const ConformanceSurface checks_right[] = {
    {"s", 1, -1, NULL, -1, NULL, NULL, false, false,
     "{\"isValid\":{\"root\":false},\"validationErrors\":{\"root\":[\"No.\"]},\"validationResults\":{\"root\":["
     "{\"valid\":false,\"message\":\"No.\",\"severity\":\"error\"},{\"valid\":false,\"message\":\"Soft.\",\"severity\":\"warning\"}]},"
     "\"validationResult\":{\"root\":{\"valid\":false}}}"}};
static const ConformanceSurface checks_wrong[] = {{"s", 1, -1, NULL, -1, NULL, NULL, false, false, "{\"isValid\":{\"root\":true}}"}};
static const ConformanceStep checks_right_steps[] = {{checked, 1, NULL, checks_right, 1, -1, NULL, 0, NULL, 0}};
static const ConformanceStep checks_wrong_steps[] = {{checked, 1, NULL, checks_wrong, 1, -1, NULL, 0, NULL, 0}};

static ConformanceCase message_case(const ConformanceStep *steps, uint32_t count) {
    ConformanceCase test_case = {"suite", "case", action_messages, case_run, NULL, true, catalogs, 1, steps, NULL, count, NULL, NULL, 0,
                                 NULL, NULL, NULL, NULL, NULL, NULL};
    return test_case;
}

static void checks_are_judged(ctest_t *test) {
    ConformanceCase test_case = message_case(checks_right_steps, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    test_case = message_case(checks_wrong_steps, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
}

static void accessibility_attributes_are_judged(ctest_t *test) {
    ConformanceCase test_case = message_case(bound_steps, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    test_case = message_case(other_steps, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    CHECK(test, strstr(verdict.text, "accessibility attribute mismatch on component t: label") != NULL);
}

static void states_and_errors_are_judged(ctest_t *test) {
    ConformanceCase test_case = message_case(right_steps, 2);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    test_case = message_case(wrong_steps, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    CHECK(test, strstr(verdict.text, "property mismatch") != NULL);
    test_case = message_case(error_steps, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    test_case = message_case(category_steps, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    CHECK(test, strstr(verdict.text, "category mismatch") != NULL);
}

static const char *const watched[] = {"/a", "/b", NULL};
static const char *const fired_a[] = {"/a", NULL};
static const char *const value_paths[] = {"/a", NULL};
static const char *const value_texts[] = {"2", NULL};
static const ConformanceError forbidden = {"DataError", NULL, NULL, NULL, NULL, NULL};

static const ConformanceDataStep data_steps[] = {
    {data_op_get, "/a", NULL, "1", false, data_type_any, NULL, NULL, -1, NULL, NULL, -1},
    {data_op_set, "/a",
     "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"data-model\",\"path\":\"/a\",\"value\":2}}", NULL, false,
     data_type_any, NULL, fired_a, 1, value_paths, value_texts, 1},
    {data_op_get, "/c", NULL, NULL, true, data_type_any, NULL, NULL, -1, NULL, NULL, -1},
    {data_op_get, "/l", NULL, NULL, false, data_type_list, NULL, NULL, -1, NULL, NULL, -1},
    {data_op_get, "/__proto__/x", NULL, NULL, false, data_type_any, &forbidden, NULL, -1, NULL, NULL, -1},
};

static void data_cases_watch_values(ctest_t *test) {
    ConformanceCase test_case = {"data", "case", action_data, case_run, NULL, false, NULL, 0, NULL, data_steps, 5,
                                 "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"data-model\",\"catalogId\":\"data-model\","
                                 "\"dataModel\":{\"a\":1,\"b\":true,\"l\":[]}}}",
                                 watched, 2, NULL, NULL, NULL, NULL, NULL, NULL};
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
}

static void skipped_cases_keep_their_reason(ctest_t *test) {
    ConformanceCase test_case = {"suite", "case", action_messages, case_skipped, "protocol version 0.9", false, NULL, 0, NULL, NULL, 0,
                                 NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL};
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_skipped);
    CHECK_EQ_STR(test, verdict.text, "protocol version 0.9");
}

static const char *const create_sent[] = {"{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"basic\","
                                          "\"sendDataModel\":true,\"dataModel\":{\"n\":1}}}",
                                          NULL};
static const ConformanceStep sent_steps[] = {{create_sent, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};

static void renderer_data_model_is_judged(ctest_t *test) {
    ConformanceCase test_case = message_case(sent_steps, 1);
    test_case.action = action_renderer_data_model;
    test_case.version = "1.0";
    test_case.expected = "{\"version\":\"1.0\",\"surfaces\":{\"s\":{\"n\":1}}}";
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    test_case.version = "0.9";
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    test_case.expected = "null";
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
}

static const char *const create_main[] = {"{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"catalogId\":\"basic\"}}", NULL};
static const ConformanceStep main_steps[] = {{create_main, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};
static const ConformanceOp sku_ops[] = {{records_op_string, "sku", 0, 0}, {records_op_string, "A-1", 0, 0}, {records_op_object, NULL, 0, 1}};

static ConformanceRpc agent_rpc(void) {
    ConformanceRpc rpc = {NULL, {NULL, 0, NULL}, NULL, NULL, "q1", {sku_ops, 3, "lookup"},
                          "{\"version\":\"1.0\",\"callAgentFunction\":{\"surfaceId\":\"main\",\"functionCallId\":\"q1\","
                          "\"callFunction\":{\"@call\":\"lookup\",\"catalogId\":\"basic\",\"args\":{\"sku\":\"A-1\"}}}}",
                          false, rpc_after_none, NULL,
                          "{\"version\":\"1.0\",\"agentFunctionResponse\":{\"functionCallId\":\"q1\",\"value\":{\"n\":2}}}", "{\"n\":2}",
                          false, false};
    return rpc;
}

static void agent_calls_are_judged(ctest_t *test) {
    ConformanceCase test_case = message_case(main_steps, 1);
    ConformanceRpc rpc = agent_rpc();
    test_case.action = action_rpc;
    test_case.rpc = &rpc;
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    rpc.result = "{\"n\":3}";
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    rpc.second = true;
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    rpc.second = false;
    rpc.after = rpc_after_dispose;
    rpc.late = true;
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
}

static const ProtocolCatalog *const doubled[] = {&basic, &basic};
static const ConformanceStep doubled_steps[] = {{create, 0, &catalog, NULL, 0, -1, doubled, 2, NULL, 0}};
static const ConformanceStep doubled_quiet_steps[] = {{create, 0, NULL, NULL, 0, -1, doubled, 2, NULL, 0}};

static void added_catalogs_are_judged(ctest_t *test) {
    ConformanceCase test_case = message_case(doubled_steps, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    test_case.steps = doubled_quiet_steps;
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
}

static const ConformancePiece growth_pieces[] = {
    {"[{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"basic\"}},", false, ""},
    {"{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"t{i}\",\"component\":\"Text\","
     "\"text\":\"n{i}\"}]}}",
     true, ","},
    {"]", false, ""}};
static const ConformancePiece broken_pieces[] = {{"[{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":7}}]", false, ""}};

static void growth_is_counted(ctest_t *test) {
    ConformanceScaling scaling = {growth_pieces, 3, {20, 80}, 1000.0, protocol_allow_all};
    ConformanceCase test_case = message_case(NULL, 0);
    test_case.action = action_scaling;
    test_case.scaling = &scaling;
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    scaling.max_ratio = 1.0e-9;
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    scaling.pieces = broken_pieces;
    scaling.piece_count = 1;
    scaling.max_ratio = 1000.0;
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
}

static const ProtocolCatalog view_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json",
                                           "1.0", strings, NULL, types, properties, NULL, 5, 0, catalog_open_functions,
                                           locations, 0, NULL, NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const view_catalogs[] = {&view_basic};

static const char *const view_create[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
    "\"dataModel\":{\"who\":\"Ada\",\"desc\":\"Saves\"},"
    "\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"btn\",\"txt\"]},"
    "{\"id\":\"btn\",\"component\":\"Button\",\"child\":\"lbl\",\"action\":{\"event\":{\"name\":\"press\",\"context\":{\"who\":{\"@path\":\"/who\"}}}},"
    "\"@accessibility\":{\"label\":\"Save item\",\"description\":{\"@path\":\"/desc\"},\"live\":\"polite\"}},"
    "{\"id\":\"lbl\",\"component\":\"Text\",\"text\":\"Go\"},{\"id\":\"txt\",\"component\":\"Text\",\"text\":\"Hello\"}]}}",
    NULL};
static const char *const view_add[] = {
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"btn\",\"btn2\",\"btn3\",\"txt\"]},"
    "{\"id\":\"btn2\",\"component\":\"Button\",\"child\":\"lbl2\",\"action\":{\"event\":{\"name\":\"second\"}}},"
    "{\"id\":\"btn3\",\"component\":\"Button\",\"child\":\"lbl3\",\"action\":{\"event\":{\"name\":\"third\",\"userMessage\":\"hi\"}}},"
    "{\"id\":\"lbl2\",\"component\":\"Text\",\"text\":\"Two\"},{\"id\":\"lbl3\",\"component\":\"Text\",\"text\":\"Three\"}]}}",
    NULL};
static const char *const view_cycle[] = {
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"btn\",\"btn2\",\"btn3\",\"txt\",\"cyc\"]},"
    "{\"id\":\"cyc\",\"component\":\"Column\",\"children\":[\"root\"]}]}}",
    NULL};
static const ConformanceStep view_steps[] = {{view_create, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                             {view_add, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                             {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};
static const ConformanceStep view_both_steps[] = {
    {view_create, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
    {view_add, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
    {view_cycle, 1, NULL, NULL, 0, protocol_allow_dangling | protocol_allow_orphans | protocol_allow_cycles, NULL, 0, NULL, 0}};

static ConformanceCase view_case(const char *expected, uint32_t count) {
    ConformanceCase test_case = message_case(view_steps, count);
    test_case.catalogs = view_catalogs;
    test_case.action = action_nodes;
    test_case.expected = expected;
    return test_case;
}

static void expect_view_fail(ctest_t *test, const char *expected, uint32_t count, const char *part) {
    ConformanceCase test_case = view_case(expected, count);
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    CHECK(test, strstr(verdict.text, part) != NULL);
}

static void view_actions_are_judged(ctest_t *test) {
    const char *right =
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":["
        "{\"errors\":null,\"silent\":false},"
        "{\"errors\":null,\"silent\":false},"
        "{\"tap\":\"btn2\",\"errors\":null,\"silent\":false,"
        "\"actions\":[{\"name\":\"second\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn2\",\"context\":{}}]}]}";
    ConformanceCase test_case = view_case(right, 3);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn2\","
                     "\"actions\":[{\"name\":\"other\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn2\",\"context\":{}}]}]}",
                     3, "outbound message differs");
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{\"tap\":\"btn2\","
                     "\"actions\":[{\"name\":\"second\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn2\",\"context\":{}}]}]}",
                     3, "no node on screen to tap");
}

static void view_action_context_and_empty_are_judged(ctest_t *test) {
    const char *right =
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn\","
        "\"actions\":[{\"name\":\"press\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn\",\"context\":{\"who\":\"Ada\"}}]}]}";
    ConformanceCase test_case = view_case(right, 3);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn\","
                     "\"actions\":[{\"name\":\"press\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn\",\"context\":{\"who\":\"Bob\"}}]}]}",
                     3, "outbound message differs");
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn\",\"actions\":[]}]}",
                     3, "outbound message differs");
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"actions\":[{\"name\":\"press\"}]}]}",
                     3, "did not send an expected message");
}

static void view_action_keys_are_strict(ctest_t *test) {
    const char *empty_omitted =
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn2\","
        "\"actions\":[{\"name\":\"second\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn2\"}]}]}";
    const char *with_message =
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn3\","
        "\"actions\":[{\"name\":\"third\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn3\",\"context\":{},\"userMessage\":\"hi\"}]}]}";
    ConformanceCase test_case = view_case(empty_omitted, 3);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    test_case = view_case(with_message, 3);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn\","
                     "\"actions\":[{\"name\":\"press\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn\"}]}]}",
                     3, "outbound message differs");
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn3\","
                     "\"actions\":[{\"name\":\"third\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn3\",\"context\":{}}]}]}",
                     3, "outbound message differs");
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn\","
                     "\"actions\":[{\"name\":\"press\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn\","
                     "\"context\":{\"who\":\"Ada\"},\"nmae\":\"press\"}]}]}",
                     3, "outbound message differs");
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn\","
                     "\"actions\":[{\"name\":\"press\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn\","
                     "\"context\":{\"who\":\"Ada\"},\"timestamp\":\"wrong\"}]}]}",
                     3, "outbound message differs");
}

static void view_action_match_any(ctest_t *test) {
    ConformanceCase test_case = view_case(
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn\","
        "\"actions\":[{\"name\":\"press\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn\","
        "\"context\":{\"who\":\"Ada\"},\"timestamp\":{\"$match\":\"any\"}}]}]}", 3);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn\","
                     "\"actions\":[{\"name\":\"press\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn\","
                     "\"context\":{\"who\":\"Ada\"},\"userMessage\":{\"$match\":\"any\"}}]}]}",
                     3, "outbound message differs");
}

static void check_both_case(ctest_t *test, const char *expected, uint32_t outcome) {
    ConformanceCase test_case = view_case(expected, 3);
    test_case.steps = view_both_steps;
    runner_run(&test_case, &verdict);
    if (outcome == outcome_pass) {
        CHECK_EQ_STR(test, verdict.text, "");
    }
    CHECK_EQ_U64(test, verdict.outcome, outcome);
}

static void view_errors_and_actions_share_step(ctest_t *test) {
    check_both_case(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn2\","
                    "\"errors\":[[\"\\\"code\\\":\\\"CYCLIC_REFERENCE\\\"\"]],"
                    "\"actions\":[{\"name\":\"second\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn2\",\"context\":{}}]}]}",
                    outcome_pass);
    check_both_case(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},"
                    "{\"errors\":[[\"\\\"code\\\":\\\"CYCLIC_REFERENCE\\\"\"]],\"actions\":[]}]}",
                    outcome_pass);
    check_both_case(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn2\","
                    "\"errors\":[[\"\\\"code\\\":\\\"CYCLIC_REFERENCE\\\"\"]],"
                    "\"actions\":[{\"name\":\"other\",\"surfaceId\":\"s\",\"sourceComponentId\":\"btn2\",\"context\":{}}]}]}",
                    outcome_fail);
    check_both_case(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn2\","
                    "\"errors\":[[\"\\\"code\\\":\\\"CYCLIC_REFERENCE\\\"\"]],\"actions\":[]}]}",
                    outcome_fail);
    check_both_case(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{},{},{\"tap\":\"btn2\","
                    "\"errors\":[[\"\\\"code\\\":\\\"CYCLIC_REFERENCE\\\"\"]]}]}",
                    outcome_fail);
}

static void view_accessibility_is_judged(ctest_t *test) {
    const char *right =
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{\"errors\":null,\"silent\":false,\"a11y\":["
        "{\"id\":\"btn\",\"model\":{\"description\":\"Saves\",\"live\":\"polite\"},\"core\":{\"label\":\"Save item\",\"role\":\"button\"}},"
        "{\"id\":\"txt\",\"model\":{},\"core\":{\"label\":\"Hello\",\"role\":\"text\"}}]}]}";
    ConformanceCase test_case = view_case(right, 1);
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{\"a11y\":[{\"id\":\"btn\",\"model\":{},\"core\":{\"label\":\"Wrong\"}}]}]}",
                     1, "accessibility tree mismatch on component btn: label");
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{\"a11y\":[{\"id\":\"btn\",\"model\":{},\"core\":{\"role\":\"link\"}}]}]}",
                     1, "accessibility tree mismatch on component btn: role");
    expect_view_fail(test, "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{\"a11y\":[{\"id\":\"btn\",\"model\":{\"description\":\"Wrong\"}}]}]}",
                     1, "accessibility attribute differs: description");
}

static void view_unlabelled_button_has_no_content_label(ctest_t *test) {
    const char *wrong =
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":[{}, {\"a11y\":["
        "{\"id\":\"btn2\",\"model\":{},\"core\":{\"label\":\"Two\",\"role\":\"button\"}}]}]}";
    ConformanceCase test_case = view_case(wrong, 2);
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    CHECK(test, strstr(verdict.text, "label") != NULL);
}

static const char *const modal_create[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Modal\",\"trigger\":\"open\",\"content\":\"body\"},"
    "{\"id\":\"open\",\"component\":\"Button\",\"child\":\"lbl\",\"action\":{\"event\":{\"name\":\"open_modal\"}}},"
    "{\"id\":\"lbl\",\"component\":\"Text\",\"text\":\"Open\"},{\"id\":\"body\",\"component\":\"Text\",\"text\":\"Inside\"}]}}",
    NULL};
static const ConformanceStep modal_steps[] = {{modal_create, 1, NULL, NULL, 0, -1, NULL, 0, NULL, 0},
                                              {NULL, 0, NULL, NULL, 0, -1, NULL, 0, NULL, 0}};

static void view_modal_projects_content(ctest_t *test) {
    const char *right =
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":["
        "{\"nodes\":[{\"parent\":-1,\"id\":\"root\",\"type\":\"Modal\",\"props\":[],\"actions\":[]},"
        "{\"parent\":0,\"id\":\"open\",\"type\":\"Button\",\"props\":[],\"actions\":[]},"
        "{\"parent\":1,\"id\":\"lbl\",\"type\":\"Text\",\"props\":[{\"name\":\"text\",\"value\":\"Open\"}],\"actions\":[]}]},"
        "{\"tap\":\"open\",\"actions\":[{\"name\":\"open_modal\",\"surfaceId\":\"s\",\"sourceComponentId\":\"open\",\"context\":{}}],"
        "\"nodes\":[{\"parent\":-1,\"id\":\"root\",\"type\":\"Modal\",\"props\":[],\"actions\":[]},"
        "{\"parent\":0,\"id\":\"open\",\"type\":\"Button\",\"props\":[],\"actions\":[]},"
        "{\"parent\":0,\"id\":\"body\",\"type\":\"Text\",\"props\":[{\"name\":\"text\",\"value\":\"Inside\"}],\"actions\":[]},"
        "{\"parent\":1,\"id\":\"lbl\",\"type\":\"Text\",\"props\":[{\"name\":\"text\",\"value\":\"Open\"}],\"actions\":[]}]}]}";
    ConformanceCase test_case = view_case(right, 2);
    test_case.steps = modal_steps;
    runner_run(&test_case, &verdict);
    CHECK_EQ_STR(test, verdict.text, "");
    CHECK_EQ_U64(test, verdict.outcome, outcome_pass);
    test_case.expected =
        "{\"surface\":\"s\",\"booleans\":{},\"steps\":["
        "{\"nodes\":[{\"parent\":-1,\"id\":\"root\"},{\"parent\":0,\"id\":\"open\"},{\"parent\":1,\"id\":\"lbl\"},"
        "{\"parent\":0,\"id\":\"body\"}]},{}]}";
    runner_run(&test_case, &verdict);
    CHECK_EQ_U64(test, verdict.outcome, outcome_fail);
    CHECK(test, strstr(verdict.text, "mounted node count differs") != NULL);
}

CTEST_SUITE("conformance_runner",
            {"growth_is_counted", growth_is_counted},
            {"added_catalogs_are_judged", added_catalogs_are_judged},
            {"agent_calls_are_judged", agent_calls_are_judged},
            {"renderer_data_model_is_judged", renderer_data_model_is_judged},
            {"states_and_errors_are_judged", states_and_errors_are_judged},
            {"accessibility_attributes_are_judged", accessibility_attributes_are_judged},
            {"view_actions_are_judged", view_actions_are_judged},
            {"view_action_context_and_empty_are_judged", view_action_context_and_empty_are_judged},
            {"view_action_keys_are_strict", view_action_keys_are_strict},
            {"view_action_match_any", view_action_match_any},
            {"view_errors_and_actions_share_step", view_errors_and_actions_share_step},
            {"view_modal_projects_content", view_modal_projects_content},
            {"view_accessibility_is_judged", view_accessibility_is_judged},
            {"view_unlabelled_button_has_no_content_label", view_unlabelled_button_has_no_content_label},
            {"checks_are_judged", checks_are_judged},
            {"data_cases_watch_values", data_cases_watch_values},
            {"skipped_cases_keep_their_reason", skipped_cases_keep_their_reason})
