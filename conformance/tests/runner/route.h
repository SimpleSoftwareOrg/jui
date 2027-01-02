#ifndef JUI_CONFORMANCE_TESTS_RUNNER_ROUTE_H
#define JUI_CONFORMANCE_TESTS_RUNNER_ROUTE_H

#include "conformance/tests/runner/internal.h"
#include "core/eval/eval.h"

enum {
    route_probe_cap = 32,
    route_binding_cap = 16,
    route_pipeline_cap = 8,
    route_list_cap = 32,
    route_program_bytes = 4096,
    route_pump_rounds = 16
};

typedef struct {
    uint32_t length;
    uint8_t bytes[route_program_bytes];
} RouteProbe;

typedef struct {
    uint32_t probe;
    bool check;
    uint64_t reported;
    uint32_t node;
    uint32_t rule;
} RouteBinding;

typedef struct {
    bool live;
    bool event;
    uint32_t scope;
    uint32_t first;
    uint32_t count;
    uint32_t next;
    const ConformanceRouteStep *step;
    uint32_t context;
    uint32_t message;
    uint32_t result;
} RoutePipeline;

typedef struct {
    RouteProbe probes[route_probe_cap];
    uint32_t probe_of[records_cap_component];
    RouteBinding bindings[route_binding_cap];
    uint32_t binding_count;
    RoutePipeline pipelines[route_pipeline_cap];
    uint32_t ids[route_list_cap];
    uint32_t id_count;
    uint32_t sent[route_list_cap];
    uint32_t sent_count;
    uint32_t errors[route_list_cap];
    uint32_t error_count;
    uint32_t actions[route_list_cap];
    uint32_t action_count;
    uint32_t returns[route_list_cap];
    uint32_t return_count;
    uint32_t local[records_cap_catalog];
    uint32_t surface;
    uint32_t default_slot;
    uint32_t sequence;
    bool moved;
    bool deleted;
    bool overflow;
    bool inactive;
    const ConformanceRoute *route;
    JuiExpr machine;
    JuiRouting routing;
} RouteState;

extern RouteState route_state;

void route_feed(const char *message);
void route_pump(void);
__attribute__((warn_unused_result)) uint32_t route_doubles_take(uint8_t *records, uint32_t used);
void route_report(const char *code, VText message);
void route_evaluate_all(void);
__attribute__((warn_unused_result)) uint32_t route_data_node(void);
void route_start_pipeline(const ConformanceRouteStep *step, uint32_t first, bool event);
void route_add_binding(uint32_t probe, bool check, uint32_t rule);
void route_drop_pipelines(void);
__attribute__((warn_unused_result)) const JuiData *runner_shadow_data(void);
__attribute__((warn_unused_result)) const RecordsFunctionCall *runner_shadow_call(void);
void runner_template_open(const ConformanceCase *test_case);
__attribute__((warn_unused_result)) JuiBytes runner_template_refusal(void);
__attribute__((warn_unused_result)) bool runner_called(const JuiExpr *expr, const char *name);
__attribute__((warn_unused_result)) JuiExprStatus runner_leaf_double(JuiExpr *expr, const JuiData *data);
__attribute__((warn_unused_result)) JuiExprStatus runner_template_answer(JuiExpr *expr, JuiExprInput input);

#endif
