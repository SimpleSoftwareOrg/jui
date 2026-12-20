#ifndef JUI_CORE_EVAL_EVAL_H
#define JUI_CORE_EVAL_EVAL_H

#include "core/expr/expr.h"

enum {
    jui_route_call_cap = 16,
    jui_route_program_bytes = 384,
    jui_route_value_bytes = 384,
    jui_route_error_cap = 8,
    jui_route_message_bytes = 160,
    jui_route_id_bytes = 12,
    jui_route_all_local = 0x3FFF,
    jui_route_all_remote = 0xFFFF,
    jui_route_name_cap = 32
};

typedef struct {
    uint32_t count;
    uint32_t dropped;
    uint32_t slot[jui_route_name_cap];
    uint64_t key[jui_route_name_cap];
} JuiRouteNames;

typedef enum {
    jui_routed_value,
    jui_routed_waiting,
    jui_routed_failed,
    jui_routed_quiet
} JuiRoutedState;

typedef struct {
    uint32_t surface;
    uint32_t catalog;
    uint32_t scope;
    bool activated;
    bool listener;
    bool fresh;
    const uint32_t *local;
    uint32_t remote;
    const JuiRouteNames *names;
} JuiRoute;

typedef struct {
    JuiRoutedState state;
    JuiExprStatus status;
    bool noted;
} JuiRouted;

typedef struct {
    uint32_t code;
    uint32_t surface;
    uint32_t ident_length;
    uint32_t message_length;
    uint8_t ident[jui_route_id_bytes];
    uint8_t message[jui_route_message_bytes];
} JuiRouteError;

JuiExprStatus jui_eval(JuiExpr *expr, JuiExprInput input, JuiValue *result);
JuiExprStatus jui_eval_answer(JuiExpr *expr, const JuiData *data);
bool jui_eval_boolean(const JuiExpr *expr, const JuiData *data, JuiValue value);
JuiBytes jui_eval_reason(void);

uint32_t jui_eval_function_bit(JuiBytes name);
JuiRouted jui_eval_route(JuiExpr *expr, JuiExprInput input, const JuiRoute *route, JuiValue *result);
uint32_t jui_eval_route_scope(void);
void jui_eval_route_release(uint32_t scope);
bool jui_eval_route_open(uint32_t scope);
uint32_t jui_eval_route_send(RecordsWriter *writer, uint32_t cause);
bool jui_eval_route_settle(const RecordsFunctionResult *result);
void jui_eval_route_cancel(uint32_t surface);
void jui_eval_route_touch(uint32_t surface);
void jui_eval_route_forget(uint32_t surface);
bool jui_eval_route_error(JuiRouteError *error);
void jui_eval_route_reset(void);
bool jui_eval_names_has(const JuiRouteNames *names, uint32_t slot, JuiBytes name);
void jui_eval_names_add(JuiRouteNames *names, uint32_t slot, JuiBytes name);
void jui_eval_names_drop(JuiRouteNames *names, uint32_t slot);
uint32_t jui_eval_rpc(JuiExpr *expr, const JuiData *data, const RecordsFunctionCall *call, RecordsWriter *writer);

#endif
