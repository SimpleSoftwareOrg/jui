#ifndef JUI_CONFORMANCE_TESTS_RUNNER_INTERNAL_H
#define JUI_CONFORMANCE_TESTS_RUNNER_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "conformance/tests/model/model.h"
#include "conformance/tests/runner/runner.h"
#include "core/data/data.h"

enum { runner_watch_cap = 8, runner_stall_limit = 8, runner_capabilities_bytes = 16384, runner_data_model_bytes = 65536 };

typedef struct {
    bool present;
    uint32_t code;
    uint32_t surface;
    uint32_t path;
    uint32_t call;
    uint32_t message;
} RunnerError;

typedef struct {
    uint32_t surface;
    VText path;
    uint32_t item;
} RunnerScope;

typedef struct {
    Protocol protocol;
    Model model;
    RunnerError error;
    ConformanceVerdict *verdict;
    uint32_t data_surface;
    uint32_t allowed;
    bool disposed;
    bool watch_present[runner_watch_cap];
    uint32_t watch_copy[runner_watch_cap];
} Runner;

extern Runner runner;

void runner_say(const char *text);
__attribute__((warn_unused_result)) uint32_t runner_health(void);
void runner_say_text(VText text);
__attribute__((warn_unused_result)) uint32_t runner_fail(const char *text, const char *detail);
__attribute__((warn_unused_result)) uint32_t runner_fail_node(const char *text, uint32_t node);

void runner_open(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) bool runner_feed(const char *message);
void runner_drain(void);
__attribute__((warn_unused_result)) uint32_t runner_rpc_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_match_error(const ConformanceError *expected);
__attribute__((warn_unused_result)) uint32_t runner_match_data_error(const ConformanceError *expected, const char *pointer);
__attribute__((warn_unused_result)) uint32_t runner_match_surface(const ConformanceSurface *surface);
__attribute__((warn_unused_result)) bool runner_values_match(uint32_t actual, const char *expected);
void runner_rows_open(const ConformanceCase *test_case);
void runner_rows_settle(void);
void runner_rows_close(void);
__attribute__((warn_unused_result)) uint32_t runner_match_row(const ConformanceComponent *expected);
__attribute__((warn_unused_result)) uint32_t runner_match_core(const char *ident, uint32_t wanted);
__attribute__((warn_unused_result)) uint32_t runner_match_core_text(VText ident, uint32_t wanted);
__attribute__((warn_unused_result)) uint32_t runner_data_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_message_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_renderer_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_scaling_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_catalog_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_route_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_dispatch_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_payload(const RunnerScope *scope, JuiBytes *payload);
__attribute__((warn_unused_result)) uint32_t runner_invoke(uint32_t surface, VText ident, uint32_t spec);
void runner_shadow_open(void);
void runner_shadow_fold(const uint8_t *records, uint32_t length);
void runner_nodes_fold(const uint8_t *records, uint32_t length);
__attribute__((warn_unused_result)) uint32_t runner_nodes_case(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) uint32_t runner_evaluate(uint32_t surface, uint32_t expression, uint32_t *value);
__attribute__((warn_unused_result)) uint32_t runner_match_checks(uint32_t surface, const char *expected);
__attribute__((warn_unused_result)) uint32_t runner_failed_check(uint32_t check, uint32_t value);
__attribute__((warn_unused_result)) bool runner_expression(uint32_t node);
__attribute__((warn_unused_result)) bool runner_evaluation_error(VText *reason);
__attribute__((warn_unused_result)) bool runner_message_holds(const char *expected, VText actual);
__attribute__((warn_unused_result)) uint32_t runner_match_values(const ConformanceStep *step);
__attribute__((warn_unused_result)) bool runner_early_refusal(const ConformanceStep *step);
__attribute__((warn_unused_result)) uint32_t runner_refused_values(const ConformanceStep *step);
__attribute__((warn_unused_result)) bool runner_same_text(uint32_t value, uint32_t wanted);

#endif
