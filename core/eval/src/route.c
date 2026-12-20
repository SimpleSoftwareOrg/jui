#include <stddef.h>
#include <string.h>

#include "route.h"

enum {
    entry_free = 0,
    entry_unsent = 1,
    entry_pending = 2,
    entry_answered = 3,
    entry_failed = 4,
    entry_cancelled = 5,
    waiting_states = 1u << entry_unsent | 1u << entry_pending,
    done_states = 1u << entry_answered | 1u << entry_failed,
    taken_states = waiting_states | done_states | 1u << entry_cancelled,
    decimal_base = 10,
    digits_cap = 10,
    id_least = 2
};

static const uint8_t id_prefix = 'r';
static const uint8_t digit_text[] = "0123456789";
static const uint8_t oversize_text[] = "Agent function answer is too large";

typedef struct {
    uint64_t key;
    uint32_t surface;
    uint32_t scope;
    uint32_t state;
    uint32_t serial;
    uint32_t age;
    bool activated;
    uint32_t program_length;
    uint32_t value_length;
    uint8_t program[jui_route_program_bytes];
    uint8_t value[jui_route_value_bytes];
} RouteEntry;

static RouteEntry entries[jui_route_call_cap];
static JuiRouteError errors[jui_route_error_cap];
static uint32_t error_used;
static uint32_t serial_next = 1;
static uint32_t scope_next = 1;
static uint32_t clock_now;
static const JuiRoute *active;
static bool noted;
static uint8_t argument_space[jui_route_program_bytes];
static const uint32_t route_any = UINT32_MAX;

typedef struct {
    uint32_t states;
    uint32_t surface;
    uint32_t scope;
    uint32_t serial;
    uint64_t key;
} RouteMatch;

static bool matches(const RouteEntry *entry, const RouteMatch *match) {
    bool state = (match->states >> entry->state & 1u) != 0;
    bool place = (match->surface == route_any || entry->surface == match->surface) &&
                 (match->scope == route_any || entry->scope == match->scope);
    bool named = (match->serial == 0 || entry->serial == match->serial) && (match->key == 0 || entry->key == match->key);
    return state && place && named;
}

static RouteEntry *pick(const RouteMatch *match) {
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        if (matches(&entries[i], match)) {
            return &entries[i];
        }
    }
    return NULL;
}

static void sweep(const RouteMatch *match, uint32_t next) {
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        entries[i].state = matches(&entries[i], match) ? next : entries[i].state;
    }
}

static uint64_t entry_key(const JuiRoute *route, uint32_t slot, JuiBytes name, uint64_t arguments) {
    uint64_t key = route_mix_word(route_mix_word(arguments, route->surface), slot);
    return route_mix(route_mix_word(key, route->scope), name.bytes, name.length);
}

static RouteEntry *find(const JuiRoute *route, uint64_t key) {
    RouteMatch match = {taken_states, route->surface, route->scope, 0, key};
    return pick(&match);
}

static RouteEntry *claim(void) {
    RouteMatch free_match = {1u << entry_free, route_any, route_any, 0, 0};
    RouteMatch done_match = {done_states, route_any, 0, 0, 0};
    RouteEntry *found = pick(&free_match);
    if (found != NULL) {
        return found;
    }
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        bool older = found == NULL || entries[i].age < found->age;
        found = matches(&entries[i], &done_match) && older ? &entries[i] : found;
    }
    return found;
}

static bool fill(RouteEntry *entry, JuiExpr *expr, const JuiRoute *route, uint32_t slot) {
    records_program_text(&expr->writer, records_op_call, expr->called.bytes, expr->called.length);
    records_program_resolve(&expr->writer, slot < records_cap_catalog ? slot : RECORDS_NO_CATALOG, RECORDS_NONE);
    uint32_t length = records_program_finish(&expr->writer, entry->program, sizeof entry->program);
    if (length == 0) {
        return false;
    }
    entry->program_length = length;
    entry->surface = route->surface;
    entry->scope = route->scope;
    entry->activated = route->activated;
    entry->state = entry_unsent;
    entry->serial = serial_next;
    entry->value_length = 0;
    serial_next = serial_next + 1 == 0 ? 1 : serial_next + 1;
    return true;
}

static JuiExprStatus push_state(JuiExpr *expr, const RouteEntry *entry) {
    if (entry->state == entry_answered) {
        JuiValue value;
        JuiBytes program = {entry->value, entry->value_length};
        return route_decode(expr, program, &value) ? jui_expr_answer(expr, value) : jui_expr_full;
    }
    return jui_expr_answer(expr, route_marker(entry->state == entry_failed ? route_failed : route_pending));
}

static uint32_t called_slot(const JuiExpr *expr, const JuiRoute *route) {
    return expr->called_catalog < records_cap_catalog ? expr->called_catalog : route->catalog;
}

static RouteEntry *entry_for(JuiExpr *expr, const JuiRoute *route, uint64_t key, const char **failure) {
    RouteEntry *entry = find(route, key);
    bool retry = entry != NULL && entry->state == entry_failed && route->fresh;
    if (entry != NULL && !retry) {
        return entry;
    }
    entry = retry ? entry : claim();
    *failure = entry == NULL ? "Too many agent function calls: " : "Agent function call is too large: ";
    if (entry == NULL || !fill(entry, expr, route, called_slot(expr, route))) {
        return NULL;
    }
    entry->key = key;
    return entry;
}

JuiExprStatus route_remote(JuiExpr *expr, const JuiData *data, const JuiRoute *route) {
    JuiSpace space = {argument_space, sizeof argument_space};
    JuiBytes arguments = {argument_space, jui_expr_constant(expr, data, expr->arguments, space)};
    const char *failure = "Agent function arguments are too large: ";
    uint64_t key = entry_key(route, called_slot(expr, route), expr->called, route_canonical(arguments));
    RouteEntry *entry = arguments.length > 0 ? entry_for(expr, route, key, &failure) : NULL;
    if (entry == NULL) {
        return eval_fail(failure, expr->called);
    }
    clock_now++;
    entry->age = clock_now;
    return push_state(expr, entry);
}

static bool local_here(const JuiExpr *expr, EvalFunction function) {
    uint32_t slot = called_slot(expr, active);
    uint32_t mask = active->local != NULL && slot < records_cap_catalog ? active->local[slot] : jui_route_all_local;
    return function != eval_function_count && (mask >> function & 1u) != 0;
}

static JuiExprStatus soft(JuiExpr *expr, JuiExprStatus status) {
    if (status != jui_expr_type_error && status != jui_expr_unknown_function) {
        return status;
    }
    noted = true;
    return jui_expr_answer(expr, eval_blank(jui_type_string));
}

static JuiExprStatus elsewhere(JuiExpr *expr, const JuiData *data) {
    if (expr->called.length > 0 && expr->called.bytes[0] == '@') {
        return eval_fail("Unknown system function: ", expr->called);
    }
    uint32_t slot = called_slot(expr, active);
    bool listed = jui_eval_names_has(active->names, slot, expr->called);
    bool remote = !listed && (slot >= records_cap_catalog || (active->remote >> slot & 1u) != 0);
    if (!active->listener || !remote) {
        eval_note_reset("Function not found: ", expr->called);
        return jui_expr_unknown_function;
    }
    return route_remote(expr, data, active);
}

static JuiExprStatus local_call(JuiExpr *expr, const JuiData *data, EvalFunction function) {
    if (function == eval_open_url && !active->activated) {
        return eval_fail("Function requires user activation: ", expr->called);
    }
    return eval_local(expr, data, function);
}

static JuiExprStatus route_answer(JuiExpr *expr, const JuiData *data) {
    EvalFunction function = eval_function_of(expr->called);
    uint32_t marker = route_marker_in(expr, expr->arguments);
    if (marker != route_none) {
        return jui_expr_answer(expr, route_marker(marker));
    }
    bool part = expr->position > 0 && route_in_template(expr->position - 1);
    if (local_here(expr, function)) {
        JuiExprStatus status = local_call(expr, data, function);
        return part && status != jui_expr_ok ? soft(expr, status) : status;
    }
    if (part) {
        eval_note_reset("Function is not available in a template part: ", expr->called);
        return soft(expr, jui_expr_unknown_function);
    }
    return elsewhere(expr, data);
}

static JuiRoutedState state_of(JuiExprStatus status, uint32_t marker) {
    if (status != jui_expr_ok) {
        return jui_routed_failed;
    }
    if (marker == route_none) {
        return jui_routed_value;
    }
    return marker == route_failed ? jui_routed_quiet : jui_routed_waiting;
}

static bool captured(const JuiExpr *expr) {
    return expr->capture && (active->names == NULL || jui_eval_names_has(active->names, called_slot(expr, active), expr->called));
}

static JuiExprStatus called(JuiExpr *expr, const JuiData *data) {
    return captured(expr) ? jui_eval_answer(expr, data) : route_answer(expr, data);
}

static JuiExprStatus route_run(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    JuiExprStatus status = eval_start(expr, input, result);
    bool calling = status == jui_expr_ok;
    for (uint32_t i = 0; calling && i <= records_cap_program_ops; i++) {
        status = jui_expr_resume(expr, input, result);
        calling = status == jui_expr_call;
        status = calling ? called(expr, input.data) : status;
        calling = calling && status == jui_expr_ok;
    }
    return eval_explained(status);
}

JuiRouted jui_eval_route(JuiExpr *expr, JuiExprInput input, const JuiRoute *route, JuiValue *result) {
    JuiRouted routed = {jui_routed_value, jui_expr_ok, false};
    noted = false;
    active = route;
    route_map_templates(input.program);
    routed.status = route_run(expr, input, result);
    active = NULL;
    routed.noted = noted;
    uint32_t marker = routed.status == jui_expr_ok ? route_marker_in(expr, *result) : route_none;
    routed.state = state_of(routed.status, marker);
    if (routed.state != jui_routed_value) {
        *result = eval_blank(jui_type_null);
    }
    return routed;
}

uint32_t jui_eval_route_scope(void) {
    uint32_t scope = scope_next;
    scope_next = scope_next + 1 == 0 ? 1 : scope_next + 1;
    return scope;
}

void jui_eval_route_release(uint32_t scope) {
    RouteMatch match = {scope != 0 ? taken_states : 0, route_any, scope, 0, 0};
    sweep(&match, entry_free);
}

bool jui_eval_route_open(uint32_t scope) {
    RouteMatch match = {waiting_states, route_any, scope, 0, 0};
    return pick(&match) != NULL;
}

static uint32_t id_text(uint32_t serial, uint8_t *out) {
    uint8_t digits[digits_cap];
    uint32_t count = 0;
    do {
        digits[count] = digit_text[serial % decimal_base];
        serial /= decimal_base;
        count++;
    } while (serial > 0 && count < digits_cap);
    out[0] = id_prefix;
    for (uint32_t i = 0; i < count; i++) {
        out[1 + i] = digits[count - 1 - i];
    }
    return count + 1;
}

static RouteEntry *first_unsent(void) {
    RouteEntry *first = NULL;
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        bool earlier = first == NULL || entries[i].serial < first->serial;
        first = entries[i].state == entry_unsent && earlier ? &entries[i] : first;
    }
    return first;
}

static bool send_one(RecordsWriter *writer, RouteEntry *entry, uint32_t cause) {
    uint8_t ident[jui_route_id_bytes];
    uint32_t length = id_text(entry->serial, ident);
    RecordsAgentCall *record = records_writer_start(writer, records_kind_agent_call, cause);
    if (record == NULL) {
        return false;
    }
    record->surface = entry->surface;
    record->flags = entry->activated ? records_agent_activated : 0;
    record->call_id = records_writer_tail(writer, ident, length);
    record->program = records_writer_tail(writer, entry->program, entry->program_length);
    if (records_writer_finish(writer) == 0) {
        return false;
    }
    entry->state = entry_pending;
    return true;
}

uint32_t jui_eval_route_send(RecordsWriter *writer, uint32_t cause) {
    uint32_t sent = 0;
    for (RouteEntry *entry = first_unsent(); entry != NULL && send_one(writer, entry, cause); entry = first_unsent()) {
        sent++;
    }
    return sent;
}

static uint32_t serial_of(JuiBytes ident) {
    uint32_t serial = 0;
    if (ident.length < id_least || ident.length > digits_cap + 1 || ident.bytes[0] != id_prefix) {
        return 0;
    }
    for (uint32_t i = 1; i < ident.length; i++) {
        uint8_t digit = ident.bytes[i];
        if (digit < '0' || digit > '9' || serial > UINT32_MAX / decimal_base) {
            return 0;
        }
        serial = serial * decimal_base + (uint32_t)(digit - '0');
    }
    return serial;
}

static RouteEntry *waiting_entry(JuiBytes ident) {
    uint32_t serial = serial_of(ident);
    RouteMatch match = {serial != 0 ? waiting_states : 0, route_any, route_any, serial, 0};
    return pick(&match);
}

static void report(uint32_t code, const RouteEntry *entry, JuiBytes ident, JuiBytes message) {
    if (error_used >= jui_route_error_cap) {
        return;
    }
    JuiRouteError *error = &errors[error_used];
    error->code = code;
    error->surface = entry->surface;
    error->ident_length = ident.length < jui_route_id_bytes ? ident.length : jui_route_id_bytes;
    error->message_length = message.length < jui_route_message_bytes ? message.length : jui_route_message_bytes;
    memcpy(error->ident, ident.bytes, error->ident_length);
    if (error->message_length > 0) {
        memcpy(error->message, message.bytes, error->message_length);
    }
    error_used++;
}

static JuiBytes span_bytes(const RecordsFunctionResult *result, RecordsSpan span) {
    JuiBytes bytes = {records_span_bytes(&result->header, span), span.length};
    return bytes;
}

bool jui_eval_route_settle(const RecordsFunctionResult *result) {
    JuiBytes ident = span_bytes(result, result->call_id);
    JuiBytes value = span_bytes(result, result->value);
    RouteEntry *entry = waiting_entry(ident);
    if (entry == NULL) {
        return false;
    }
    bool fits = result->code == 0 && value.length <= sizeof entry->value && value.length > 0;
    entry->state = fits ? entry_answered : entry_failed;
    if (fits) {
        memcpy(entry->value, value.bytes, value.length);
        entry->value_length = value.length;
        return true;
    }
    JuiBytes oversize = {oversize_text, sizeof oversize_text - 1};
    report(result->code != 0 ? result->code : records_code_expression_error, entry, ident,
           result->code != 0 ? span_bytes(result, result->message) : oversize);
    return true;
}

void jui_eval_route_cancel(uint32_t surface) {
    RouteMatch match = {waiting_states, surface, route_any, 0, 0};
    sweep(&match, entry_cancelled);
}

void jui_eval_route_touch(uint32_t surface) {
    RouteMatch match = {1u << entry_cancelled, surface, 0, 0, 0};
    sweep(&match, entry_free);
}

void jui_eval_route_forget(uint32_t surface) {
    RouteMatch match = {taken_states, surface, route_any, 0, 0};
    sweep(&match, entry_free);
}

bool jui_eval_route_error(JuiRouteError *error) {
    if (error_used == 0) {
        return false;
    }
    *error = errors[0];
    error_used--;
    memmove(&errors[0], &errors[1], error_used * sizeof errors[0]);
    return true;
}

void jui_eval_route_reset(void) {
    memset(entries, 0, sizeof entries);
    error_used = 0;
    serial_next = 1;
    scope_next = 1;
    clock_now = 0;
}
