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

static const uint32_t route_any = UINT32_MAX;

typedef struct {
    const JuiRoute *route;
    bool noted;
    bool unread;
} RouteCall;

typedef struct {
    uint32_t states;
    uint32_t surface;
    uint32_t scope;
    uint32_t serial;
    uint64_t key;
} RouteMatch;

static bool matches(const JuiRouteEntry *entry, const RouteMatch *match) {
    bool state = (match->states >> entry->state & 1u) != 0;
    bool place = (match->surface == route_any || entry->surface == match->surface) &&
                 (match->scope == route_any || entry->scope == match->scope);
    bool named = (match->serial == 0 || entry->serial == match->serial) && (match->key == 0 || entry->key == match->key);
    return state && place && named;
}

static JuiRouteEntry *pick(JuiRouteBook *book, const RouteMatch *match) {
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        if (matches(&book->entries[i], match)) {
            return &book->entries[i];
        }
    }
    return NULL;
}

static void sweep(JuiRouteBook *book, const RouteMatch *match, uint32_t next) {
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        book->entries[i].state = matches(&book->entries[i], match) ? next : book->entries[i].state;
    }
}

static uint64_t entry_key(const JuiRoute *route, uint32_t slot, JuiBytes name, uint64_t arguments) {
    uint64_t key = route_mix_word(route_mix_word(arguments, route->surface), slot);
    return jui_bytes_mix(route_mix_word(key, route->scope), name);
}

static JuiRouteEntry *find(const JuiRoute *route, uint64_t key) {
    RouteMatch match = {taken_states, route->surface, route->scope, 0, key};
    return pick(&route->routing->book, &match);
}

static JuiRouteEntry *claim(JuiRouteBook *book) {
    RouteMatch free_match = {1u << entry_free, route_any, route_any, 0, 0};
    RouteMatch done_match = {done_states, route_any, 0, 0, 0};
    JuiRouteEntry *found = pick(book, &free_match);
    if (found != NULL) {
        return found;
    }
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        bool older = found == NULL || book->entries[i].age < found->age;
        found = matches(&book->entries[i], &done_match) && older ? &book->entries[i] : found;
    }
    return found;
}

static bool fill(JuiRouteEntry *entry, JuiExpr *expr, const JuiRoute *route, uint32_t slot) {
    JuiRouteBook *book = &route->routing->book;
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
    entry->serial = book->serial_next;
    entry->value_length = 0;
    book->serial_next = book->serial_next + 1 == 0 ? 1 : book->serial_next + 1;
    return true;
}

static JuiExprStatus push_state(JuiRouteScratch *scratch, JuiExpr *expr, const JuiRouteEntry *entry) {
    if (entry->state == entry_answered) {
        JuiValue value;
        JuiBytes program = {entry->value, entry->value_length};
        return route_decode(scratch, expr, program, &value) ? jui_expr_answer(expr, value) : jui_expr_full;
    }
    return jui_expr_answer(expr, route_marker(entry->state == entry_failed ? route_failed : route_pending));
}

static uint32_t called_slot(const JuiExpr *expr, const JuiRoute *route) {
    return expr->called_catalog < records_cap_catalog ? expr->called_catalog : route->catalog;
}

static JuiRouteEntry *entry_for(JuiExpr *expr, const JuiRoute *route, uint64_t key, const char **failure) {
    JuiRouteEntry *entry = find(route, key);
    bool retry = entry != NULL && entry->state == entry_failed && route->fresh;
    if (entry != NULL && !retry) {
        return entry;
    }
    entry = retry ? entry : claim(&route->routing->book);
    *failure = entry == NULL ? "Too many agent function calls: " : "Agent function call is too large: ";
    if (entry == NULL || !fill(entry, expr, route, called_slot(expr, route))) {
        return NULL;
    }
    entry->key = key;
    return entry;
}

JuiExprStatus route_remote(JuiExpr *expr, const JuiData *data, const JuiRoute *route) {
    JuiRouting *routing = route->routing;
    JuiSpace space = {routing->scratch.arguments, sizeof routing->scratch.arguments};
    JuiBytes arguments = {routing->scratch.arguments, jui_expr_constant(expr, data, expr->arguments, space)};
    const char *failure = "Agent function arguments are too large: ";
    uint64_t key = entry_key(route, called_slot(expr, route), expr->called, route_canonical(&routing->scratch, arguments));
    JuiRouteEntry *entry = arguments.length > 0 ? entry_for(expr, route, key, &failure) : NULL;
    if (entry == NULL) {
        return eval_fail(failure, expr->called);
    }
    routing->book.clock_now++;
    entry->age = routing->book.clock_now;
    return push_state(&routing->scratch, expr, entry);
}

static bool local_here(const RouteCall *call, const JuiExpr *expr, EvalFunction function) {
    const JuiRoute *route = call->route;
    uint32_t slot = called_slot(expr, route);
    uint32_t mask = route->local != NULL && slot < records_cap_catalog ? route->local[slot] : jui_route_all_local;
    return function != eval_function_count && (mask >> function & 1u) != 0;
}

static JuiExprStatus soft(RouteCall *call, JuiExpr *expr, JuiExprStatus status) {
    if (status != jui_expr_type_error && status != jui_expr_unknown_function) {
        return status;
    }
    call->noted = true;
    return jui_expr_answer(expr, eval_blank(jui_type_string));
}

static JuiExprStatus elsewhere(const RouteCall *call, JuiExpr *expr, const JuiData *data) {
    const JuiRoute *route = call->route;
    if (expr->called.length > 0 && expr->called.bytes[0] == '@') {
        return eval_fail("Unknown system function: ", expr->called);
    }
    uint32_t slot = called_slot(expr, route);
    bool listed = jui_eval_names_has(route->names, slot, expr->called);
    bool remote = !listed && (slot >= records_cap_catalog || (route->remote >> slot & 1u) != 0);
    if (!route->listener || !remote) {
        eval_note_reset("Function not found: ", expr->called);
        return jui_expr_unknown_function;
    }
    return route_remote(expr, data, route);
}

static JuiExprStatus local_call(RouteCall *call, JuiExpr *expr, const JuiData *data, EvalFunction function) {
    if (function == eval_open_url && !call->route->activated) {
        JuiExprStatus status = eval_fail("Function requires user activation: ", expr->called);
        route_open_refused(call->route->routing, call->route->surface, jui_eval_reason());
        return status;
    }
    JuiExprStatus status = eval_local(expr, data, function, call->route);
    call->unread = call->unread || (function == eval_regex && status == jui_expr_type_error);
    return status;
}

static JuiExprStatus route_answer(RouteCall *call, JuiExpr *expr, const JuiData *data) {
    EvalFunction function = eval_function_of(expr->called);
    uint32_t marker = route_marker_in(&call->route->routing->scratch, expr, expr->arguments);
    if (marker != route_none) {
        return jui_expr_answer(expr, route_marker(marker));
    }
    bool part = expr->position > 0 && route_in_template(&call->route->routing->scratch, expr->position - 1);
    if (local_here(call, expr, function)) {
        JuiExprStatus status = local_call(call, expr, data, function);
        return part && status != jui_expr_ok ? soft(call, expr, status) : status;
    }
    if (part) {
        eval_note_reset("Function is not available in a template part: ", expr->called);
        return soft(call, expr, jui_expr_unknown_function);
    }
    return elsewhere(call, expr, data);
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

static bool captured(const RouteCall *call, const JuiExpr *expr) {
    const JuiRoute *route = call->route;
    return expr->capture && (route->names == NULL || jui_eval_names_has(route->names, called_slot(expr, route), expr->called));
}

static JuiExprStatus called(RouteCall *call, JuiExpr *expr, const JuiData *data) {
    return captured(call, expr) ? jui_eval_answer(expr, data) : route_answer(call, expr, data);
}

static JuiExprStatus route_run(RouteCall *call, JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    JuiExprStatus status = eval_start(expr, input, result);
    bool calling = status == jui_expr_ok;
    for (uint32_t i = 0; calling && i <= records_cap_program_ops; i++) {
        status = jui_expr_resume(expr, input, result);
        calling = status == jui_expr_call;
        status = calling ? called(call, expr, input.data) : status;
        calling = calling && status == jui_expr_ok;
    }
    return eval_explained(status);
}

JuiRouted jui_eval_route(JuiExpr *expr, JuiExprInput input, const JuiRoute *route, JuiValue *result) {
    JuiRouted routed = {jui_routed_value, jui_expr_ok, false, false};
    RouteCall call = {route, false, false};
    route_map_templates(&route->routing->scratch, input.program);
    routed.status = route_run(&call, expr, input, result);
    if (routed.status == jui_expr_full && jui_expr_forget(expr)) {
        routed.status = route_run(&call, expr, input, result);
    }
    routed.noted = call.noted;
    routed.unread = call.unread;
    uint32_t marker = routed.status == jui_expr_ok ? route_marker_in(&route->routing->scratch, expr, *result) : route_none;
    routed.state = state_of(routed.status, marker);
    if (routed.state != jui_routed_value) {
        *result = eval_blank(jui_type_null);
    }
    return routed;
}

uint32_t jui_eval_route_scope(JuiRouting *routing) {
    uint32_t scope = routing->book.scope_next;
    routing->book.scope_next = routing->book.scope_next + 1 == 0 ? 1 : routing->book.scope_next + 1;
    return scope;
}

void jui_eval_route_release(JuiRouting *routing, uint32_t scope) {
    RouteMatch match = {scope != 0 ? taken_states : 0, route_any, scope, 0, 0};
    sweep(&routing->book, &match, entry_free);
}

bool jui_eval_route_open(JuiRouting *routing, uint32_t scope) {
    RouteMatch match = {waiting_states, route_any, scope, 0, 0};
    return pick(&routing->book, &match) != NULL;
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

static JuiRouteEntry *first_unsent(JuiRouteBook *book) {
    JuiRouteEntry *first = NULL;
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        bool earlier = first == NULL || book->entries[i].serial < first->serial;
        first = book->entries[i].state == entry_unsent && earlier ? &book->entries[i] : first;
    }
    return first;
}

static bool send_one(RecordsWriter *writer, JuiRouteEntry *entry, uint32_t cause) {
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

uint32_t jui_eval_route_send(JuiRouting *routing, RecordsWriter *writer, uint32_t cause) {
    JuiRouteBook *book = &routing->book;
    uint32_t sent = 0;
    for (JuiRouteEntry *entry = first_unsent(book); entry != NULL && send_one(writer, entry, cause); entry = first_unsent(book)) {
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

static JuiRouteEntry *waiting_entry(JuiRouteBook *book, JuiBytes ident) {
    uint32_t serial = serial_of(ident);
    RouteMatch match = {serial != 0 ? waiting_states : 0, route_any, route_any, serial, 0};
    return pick(book, &match);
}

static JuiBytes span_bytes(const RecordsFunctionResult *result, RecordsSpan span) {
    JuiBytes bytes = {records_span_bytes(&result->header, span), span.length};
    return bytes;
}

static JuiRouteError *keep_error(JuiRouteBook *book, uint32_t surface, JuiBytes message) {
    if (book->error_used >= jui_route_error_cap) {
        return NULL;
    }
    JuiRouteError *error = &book->errors[book->error_used];
    error->code = records_code_expression_error;
    error->surface = surface;
    error->ident_length = 0;
    error->message_length = message.length < jui_route_message_bytes ? message.length : jui_route_message_bytes;
    if (error->message_length > 0) {
        memcpy(error->message, message.bytes, error->message_length);
    }
    book->error_used++;
    return error;
}

static void report(JuiRouteBook *book, const JuiRouteEntry *entry, const RecordsFunctionResult *result) {
    JuiBytes oversize = {oversize_text, sizeof oversize_text - 1};
    JuiBytes ident = span_bytes(result, result->call_id);
    JuiBytes message = result->code != 0 ? span_bytes(result, result->message) : oversize;
    JuiRouteError *error = keep_error(book, entry->surface, message);
    if (error == NULL) {
        return;
    }
    error->code = result->code != 0 ? result->code : error->code;
    error->ident_length = ident.length < jui_route_id_bytes ? ident.length : jui_route_id_bytes;
    memcpy(error->ident, ident.bytes, error->ident_length);
}

void route_open_refused(JuiRouting *routing, uint32_t surface, JuiBytes message) {
    if (routing->collect_open) {
        routing->open.state = jui_open_refused;
        uint32_t known = surface < records_cap_surface ? surface : RECORDS_NONE;
        if (!routing->mute_refusal) {
            (void)keep_error(&routing->book, known, message);
        }
    }
}

bool jui_eval_route_settle(JuiRouting *routing, const RecordsFunctionResult *result) {
    JuiBytes ident = span_bytes(result, result->call_id);
    JuiBytes value = span_bytes(result, result->value);
    JuiRouteEntry *entry = waiting_entry(&routing->book, ident);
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
    report(&routing->book, entry, result);
    return true;
}

void jui_eval_route_cancel(JuiRouting *routing, uint32_t surface) {
    RouteMatch match = {waiting_states, surface, route_any, 0, 0};
    sweep(&routing->book, &match, entry_cancelled);
}

void jui_eval_route_touch(JuiRouting *routing, uint32_t surface) {
    RouteMatch match = {1u << entry_cancelled, surface, 0, 0, 0};
    sweep(&routing->book, &match, entry_free);
}

void jui_eval_route_forget(JuiRouting *routing, uint32_t surface) {
    RouteMatch match = {taken_states, surface, route_any, 0, 0};
    sweep(&routing->book, &match, entry_free);
}

bool jui_eval_route_error(JuiRouting *routing, JuiRouteError *error) {
    JuiRouteBook *book = &routing->book;
    if (book->error_used == 0) {
        return false;
    }
    *error = book->errors[0];
    book->error_used--;
    memmove(&book->errors[0], &book->errors[1], book->error_used * sizeof book->errors[0]);
    return true;
}

void jui_eval_route_reset(JuiRouting *routing) {
    memset(&routing->book, 0, sizeof routing->book);
    memset(&routing->open, 0, sizeof routing->open);
    routing->collect_open = false;
    routing->book.serial_next = 1;
    routing->book.scope_next = 1;
}

static bool entry_valid(const JuiRouteEntry *entry) {
    bool sized = entry->program_length <= jui_route_program_bytes && entry->value_length <= jui_route_value_bytes;
    return sized && entry->state <= entry_cancelled;
}

static bool error_valid(const JuiRouteError *error) {
    return error->ident_length <= jui_route_id_bytes && error->message_length <= jui_route_message_bytes;
}

bool jui_eval_route_valid(const JuiRouting *routing) {
    const JuiRouteBook *book = &routing->book;
    bool valid = book->error_used <= jui_route_error_cap && book->serial_next != 0 && book->scope_next != 0;
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        valid = valid && entry_valid(&book->entries[i]);
    }
    for (uint32_t i = 0; valid && i < book->error_used; i++) {
        valid = error_valid(&book->errors[i]);
    }
    return valid;
}
