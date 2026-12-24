#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/route.h"

enum { constant_bytes = 16384 };

static const uint64_t signature_basis = 1469598103934665603u;
static const uint64_t signature_prime = 1099511628211u;
static uint8_t constant[constant_bytes];

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static JuiRouted evaluate(uint32_t probe, uint32_t scope, bool fresh, JuiValue *value) {
    const RouteProbe *held = &route_state.probes[probe];
    const JuiData *data = runner_shadow_data();
    bool activated = scope != 0 && !route_state.inactive;
    JuiRoute route = {route_state.surface, route_state.default_slot, scope, activated, route_state.route->listener, fresh, route_state.local,
                     jui_route_all_remote, NULL, &route_state.routing};
    JuiExprInput input = {{held->bytes, held->length}, data, jui_data_root(data, route_state.surface), jui_expr_no_item};
    JuiRouted routed = {jui_routed_value, jui_expr_ok, false, false};
    if (held->length == 0) {
        memset(value, 0, sizeof *value);
        value->type = jui_type_null;
        value->node = jui_data_none;
        return routed;
    }
    return jui_eval_route(&route_state.machine, input, &route, value);
}

static VText reason_text(void) {
    JuiBytes reason = jui_eval_reason();
    VText text = {reason.bytes, reason.length};
    return text;
}

static uint64_t signature(VText text) {
    uint64_t hash = signature_basis;
    for (uint32_t i = 0; i < text.length; i++) {
        hash = (hash ^ text.bytes[i]) * signature_prime;
    }
    return hash;
}

static uint32_t value_node(JuiValue value) {
    JuiSpace space = {constant, sizeof constant};
    uint32_t size = jui_expr_constant(&route_state.machine, runner_shadow_data(), value, space);
    return size == 0 ? vtree_add(tree_of(), vtree_null) : model_program_bytes(&runner.model, constant, size);
}

uint32_t route_data_node(void) {
    JuiValue root;
    memset(&root, 0, sizeof root);
    root.type = jui_type_node;
    root.node = route_state.surface < records_cap_surface ? jui_data_root(runner_shadow_data(), route_state.surface) : jui_data_none;
    return root.node != jui_data_none ? value_node(root) : vtree_add(tree_of(), vtree_null);
}

static bool check_passes(JuiRouted routed, JuiValue value) {
    if (routed.state != jui_routed_value) {
        return routed.state == jui_routed_waiting;
    }
    JuiBytes name = {(const uint8_t *)"valid", 5};
    bool keyed = value.type == jui_type_object || value.type == jui_type_node;
    JuiValue valid = keyed ? jui_expr_key(&route_state.machine, runner_shadow_data(), value, name) : value;
    return keyed && valid.type == jui_type_absent ? jui_expr_truthy(value) : jui_expr_truthy(valid);
}

static void note_failure(RouteBinding *binding, JuiRouted routed) {
    bool failing = routed.state == jui_routed_failed || routed.noted;
    VText reason = reason_text();
    uint64_t now = failing ? signature(reason) : 0;
    if (failing && now != binding->reported) {
        route_report("EXPRESSION_ERROR", reason);
    }
    binding->reported = now;
}

static uint32_t check_node(const RouteBinding *binding, JuiRouted routed, JuiValue value) {
    bool passes = check_passes(routed, value);
    if (binding->rule == 0) {
        return vtree_add(tree_of(), passes ? vtree_true : vtree_false);
    }
    uint32_t held = routed.state == jui_routed_value ? value_node(value) : 0;
    return passes ? vtree_add(tree_of(), vtree_null) : runner_failed_check(binding->rule, held);
}

static void evaluate_binding(RouteBinding *binding) {
    JuiValue value;
    JuiRouted routed = evaluate(binding->probe, 0, binding->node == 0, &value);
    note_failure(binding, routed);
    uint32_t node = 0;
    if (binding->check) {
        node = check_node(binding, routed, value);
    } else {
        node = routed.state == jui_routed_value ? value_node(value) : vtree_add(tree_of(), vtree_null);
    }
    if (binding->node != 0) {
        vtree_release(tree_of(), binding->node);
    }
    binding->node = node;
}

void route_add_binding(uint32_t probe, bool check, uint32_t rule) {
    if (route_state.binding_count >= route_binding_cap) {
        route_state.overflow = true;
        return;
    }
    RouteBinding *binding = &route_state.bindings[route_state.binding_count];
    binding->probe = probe;
    binding->check = check;
    binding->rule = rule;
    binding->reported = 0;
    binding->node = 0;
    route_state.binding_count++;
}

static void end_pipeline(RoutePipeline *pipeline) {
    jui_eval_route_release(&route_state.routing, pipeline->scope);
    pipeline->live = false;
}

static void put_member(uint32_t object, const char *key, uint32_t node) {
    vtree_set_key(tree_of(), node, vtree_cstring(key));
    vtree_put(tree_of(), object, node);
}

static void dispatch(RoutePipeline *pipeline) {
    VTree *tree = tree_of();
    uint32_t action = vtree_add(tree, vtree_object);
    put_member(action, "name", vtree_add_text(tree, vtree_string, vtree_cstring(pipeline->step->name)));
    put_member(action, "context", pipeline->context);
    if (pipeline->message != 0) {
        put_member(action, "userMessage", pipeline->message);
    }
    if (route_state.action_count < route_list_cap) {
        route_state.actions[route_state.action_count] = action;
        route_state.action_count++;
    }
    end_pipeline(pipeline);
}

static void keep_return(RoutePipeline *pipeline) {
    if (route_state.return_count < route_list_cap) {
        route_state.returns[route_state.return_count] = pipeline->result;
        route_state.return_count++;
    }
    end_pipeline(pipeline);
}

static bool keep_entry(RoutePipeline *pipeline, uint32_t node) {
    VTree *tree = tree_of();
    bool message = pipeline->step->has_message && pipeline->next + 1 == pipeline->count;
    if (!message) {
        put_member(pipeline->context, pipeline->step->keys[pipeline->next], node);
        return true;
    }
    uint8_t kind = tree->kind[node];
    if (kind != vtree_string && kind != vtree_null) {
        route_report("INVALID_ACTION", vtree_cstring("Action userMessage must be a string"));
        return false;
    }
    pipeline->message = kind == vtree_string ? node : 0;
    return true;
}

static bool stopped(RoutePipeline *pipeline, JuiRouted routed) {
    if (routed.state == jui_routed_value || routed.state == jui_routed_waiting) {
        return routed.state == jui_routed_waiting;
    }
    if (routed.state == jui_routed_failed) {
        route_report("EXPRESSION_ERROR", reason_text());
    }
    end_pipeline(pipeline);
    return true;
}

static bool advance_one(RoutePipeline *pipeline) {
    JuiValue value;
    route_state.inactive = pipeline->step->inactive;
    JuiRouted routed = evaluate(pipeline->first + pipeline->next, pipeline->scope, false, &value);
    if (stopped(pipeline, routed)) {
        return false;
    }
    if (routed.noted) {
        route_report("EXPRESSION_ERROR", reason_text());
    }
    if (pipeline->event && !keep_entry(pipeline, value_node(value))) {
        end_pipeline(pipeline);
        return false;
    }
    pipeline->result = pipeline->event ? pipeline->result : value_node(value);
    pipeline->next++;
    return true;
}

static void advance(RoutePipeline *pipeline) {
    while (pipeline->live && pipeline->next < pipeline->count && advance_one(pipeline)) {
    }
    if (pipeline->live && pipeline->next == pipeline->count) {
        if (pipeline->event) {
            dispatch(pipeline);
        } else {
            keep_return(pipeline);
        }
    }
}

void route_start_pipeline(const ConformanceRouteStep *step, uint32_t first, bool event) {
    for (uint32_t i = 0; i < route_pipeline_cap; i++) {
        RoutePipeline *pipeline = &route_state.pipelines[i];
        if (!pipeline->live) {
            pipeline->live = true;
            pipeline->event = event;
            pipeline->scope = jui_eval_route_scope(&route_state.routing);
            pipeline->first = first;
            pipeline->count = step->probe_count;
            pipeline->next = 0;
            pipeline->step = step;
            pipeline->context = vtree_add(tree_of(), vtree_object);
            pipeline->message = 0;
            pipeline->result = 0;
            return;
        }
    }
    route_state.overflow = true;
}

void route_drop_pipelines(void) {
    for (uint32_t i = 0; i < route_pipeline_cap; i++) {
        if (route_state.pipelines[i].live) {
            end_pipeline(&route_state.pipelines[i]);
        }
    }
}

void route_evaluate_all(void) {
    for (uint32_t i = 0; !route_state.deleted && i < route_state.binding_count; i++) {
        evaluate_binding(&route_state.bindings[i]);
    }
    for (uint32_t i = 0; i < route_pipeline_cap; i++) {
        if (route_state.pipelines[i].live) {
            advance(&route_state.pipelines[i]);
        }
    }
}
