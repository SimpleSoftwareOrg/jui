#ifndef JUI_CONFORMANCE_TESTS_RUNNER_INTERNAL_H
#define JUI_CONFORMANCE_TESTS_RUNNER_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "conformance/tests/model/model.h"
#include "conformance/tests/runner/runner.h"

enum { runner_watch_cap = 8, runner_stall_limit = 8, runner_capabilities_bytes = 16384, runner_data_model_bytes = 65536 };

typedef struct {
    bool present;
    uint32_t code;
    uint32_t surface;
    uint32_t path;
    uint32_t call;
} RunnerError;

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
void runner_say_text(VText text);
uint32_t runner_fail(const char *text, const char *detail);
uint32_t runner_fail_node(const char *text, uint32_t node);

void runner_open(const ConformanceCase *test_case);
bool runner_feed(const char *message);
void runner_drain(void);
uint32_t runner_rpc_case(const ConformanceCase *test_case);
uint32_t runner_match_error(const ConformanceError *expected);
uint32_t runner_match_data_error(const ConformanceError *expected, const char *pointer);
uint32_t runner_match_surface(const ConformanceSurface *surface);
bool runner_values_match(uint32_t actual, const char *expected);
uint32_t runner_data_case(const ConformanceCase *test_case);
uint32_t runner_message_case(const ConformanceCase *test_case);
uint32_t runner_renderer_case(const ConformanceCase *test_case);
uint32_t runner_scaling_case(const ConformanceCase *test_case);
uint32_t runner_catalog_case(const ConformanceCase *test_case);

#endif
