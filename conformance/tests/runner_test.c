#include <string.h>

#include "conformance/tests/runner/runner.h"
#include "ctest/ctest.h"

static ConformanceVerdict verdict;

static const char strings[] = "Text\000Column\000text\000Field";
static const CatalogType types[] = {{0, catalog_type_declared, 0, 1, 0, 0, 0, 0, 0, 0},
                                    {5, 0, 0, 0, 0, 0, 0, 0, 0, 0},
                                    {17, catalog_type_declared | catalog_type_checkable, 0, 0, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty properties[] = {{12, catalog_kind_dynamic_string, catalog_property_required, 0, 0, 0}};
static const ProtocolCatalog basic = {"basic", "1.0", strings, NULL, types, properties, NULL, 3, 0, catalog_open_functions,
                                      NULL, 0, NULL, NULL, NULL, NULL, NULL, 0};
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

CTEST_SUITE("conformance_runner",
            {"growth_is_counted", growth_is_counted},
            {"added_catalogs_are_judged", added_catalogs_are_judged},
            {"agent_calls_are_judged", agent_calls_are_judged},
            {"renderer_data_model_is_judged", renderer_data_model_is_judged},
            {"states_and_errors_are_judged", states_and_errors_are_judged},
            {"accessibility_attributes_are_judged", accessibility_attributes_are_judged},
            {"checks_are_judged", checks_are_judged},
            {"data_cases_watch_values", data_cases_watch_values},
            {"skipped_cases_keep_their_reason", skipped_cases_keep_their_reason})
