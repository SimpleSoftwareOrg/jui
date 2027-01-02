#ifndef JUI_CONFORMANCE_TESTS_RUNNER_RUNNER_H
#define JUI_CONFORMANCE_TESTS_RUNNER_RUNNER_H

#include <stdbool.h>
#include <stdint.h>

#include "protocol/protocol.h"

enum {
    case_run = 0,
    case_skipped = 1,
    case_not_implemented = 2
};

enum {
    action_messages = 0,
    action_data = 1,
    action_capabilities = 2,
    action_renderer_data_model = 3,
    action_rpc = 4,
    action_scaling = 5,
    action_catalog = 6,
    action_route = 7,
    action_dispatch = 8,
    action_nodes = 9
};

enum {
    route_evaluate = 0,
    route_respond = 1,
    route_update = 2,
    route_cancel = 3,
    route_delete = 4
};

enum {
    route_as_binding = 0,
    route_as_check = 1,
    route_as_action = 2,
    route_as_event = 3
};

enum {
    rpc_after_none = 0,
    rpc_after_cancel = 1,
    rpc_after_dispose = 2
};

enum {
    data_op_get = 0,
    data_op_set = 1,
    data_op_delete = 2,
    data_op_dispose = 3,
    data_op_mutate_input = 4
};

enum {
    data_type_any = 0,
    data_type_list = 1,
    data_type_object = 2
};

enum {
    outcome_pass = 0,
    outcome_fail = 1,
    outcome_not_implemented = 2,
    outcome_skipped = 3,
    outcome_count = 4
};

enum { runner_reason_bytes = 512 };

typedef struct {
    const char *category;
    const char *code;
    const char *surface_id;
    const char *path;
    const char *function_call_id;
    const char *message;
} ConformanceError;

enum {
    value_exact = 0,
    value_validity = 1,
    value_parts = 2
};

typedef struct {
    const char *surface;
    const char *component;
    const char *property;
    uint32_t mode;
    const char *expect;
    const ConformanceError *error;
    const char *call;
} ConformanceValue;

typedef struct {
    const char *ident;
    const char *properties;
} ConformanceComponent;

typedef struct {
    const char *ident;
    int32_t exists;
    int32_t send_data_model;
    const ConformanceComponent *components;
    int32_t component_count;
    const char *data_model;
    const char *metadata;
    bool accessibility;
    bool subset;
    const char *checks;
} ConformanceSurface;

typedef struct {
    const char *const *messages;
    uint32_t message_count;
    const ConformanceError *error;
    const ConformanceSurface *surfaces;
    uint32_t surface_count;
    int32_t allowed;
    const ProtocolCatalog *const *catalogs;
    uint32_t catalog_count;
    const ConformanceValue *values;
    uint32_t value_count;
} ConformanceStep;

typedef struct {
    uint32_t action;
    const char *path;
    const char *message;
    const char *expect;
    bool expect_absent;
    uint32_t expect_type;
    const ConformanceError *error;
    const char *const *notified;
    int32_t notified_count;
    const char *const *value_paths;
    const char *const *values;
    int32_t value_count;
} ConformanceDataStep;

typedef struct {
    uint32_t code;
    const char *text;
    double number;
    uint32_t count;
} ConformanceOp;

typedef struct {
    const ConformanceOp *ops;
    uint32_t op_count;
    const char *function;
} ConformanceProgram;

typedef struct {
    const char *message;
    ConformanceProgram mock;
    const char *mock_error;
    const char *response;
    const char *call_id;
    ConformanceProgram call;
    const char *outbound;
    bool second;
    uint32_t after;
    const char *cancel;
    const char *inbound;
    const char *result;
    bool late;
    bool evaluate;
} ConformanceRpc;

typedef struct {
    const char *text;
    bool repeat;
    const char *separator;
} ConformancePiece;

typedef struct {
    const ConformancePiece *pieces;
    uint32_t piece_count;
    uint32_t sizes[2];
    double max_ratio;
    int32_t allowed;
} ConformanceScaling;

typedef struct {
    const char *name;
    int32_t returns;
    int32_t callers;
} ConformanceFunction;

typedef struct {
    const char *refusal;
    bool refused;
    const char *message;
    const char *catalog_id;
    const char *version;
    const char *const *components;
    int32_t component_count;
    const ConformanceFunction *functions;
    int32_t function_count;
    bool builtin;
    int32_t contained;
    const char *const *metadata_names;
    const char *const *metadata_values;
    int32_t metadata_count;
} ConformanceCatalogCheck;

typedef struct {
    uint32_t kind;
    uint32_t role;
    const char *message;
    uint32_t probe_count;
    const char *const *keys;
    bool has_message;
    const char *name;
    uint32_t call;
    const char *answer;
    const char *outbound;
    bool any_order;
    const char *errors;
    const char *values;
    const char *actions;
    const char *rule;
    const char *returns;
    const char *data;
    bool inactive;
} ConformanceRouteStep;

typedef struct {
    const char *name;
    const char *effect;
    const char *code;
    const char *message;
} ConformanceRouteDouble;

typedef struct {
    const ConformanceRouteStep *steps;
    uint32_t step_count;
    bool listener;
    const char *const *setup;
    uint32_t setup_count;
    const char *const *locals;
    uint32_t local_count;
    const ConformanceRouteDouble *doubles;
    uint32_t double_count;
} ConformanceRoute;

typedef struct {
    const char *suite;
    const char *name;
    uint32_t action;
    uint32_t status;
    const char *reason;
    bool strict;
    const ProtocolCatalog *const *catalogs;
    uint32_t catalog_count;
    const ConformanceStep *steps;
    const ConformanceDataStep *data_steps;
    uint32_t step_count;
    const char *initial;
    const char *const *watch;
    uint32_t watch_count;
    const char *expected;
    const char *version;
    const ConformanceRpc *rpc;
    const ConformanceScaling *scaling;
    const ConformanceCatalogCheck *catalog;
    const ConformanceRoute *route;
} ConformanceCase;

typedef struct {
    uint32_t outcome;
    uint32_t length;
    char text[runner_reason_bytes];
} ConformanceVerdict;

void runner_run(const ConformanceCase *test_case, ConformanceVerdict *verdict);
__attribute__((warn_unused_result)) int32_t runner_main(int32_t argc, char **argv, const ConformanceCase *cases, uint32_t count);

#endif
