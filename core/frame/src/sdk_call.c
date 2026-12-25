#include "context.h"

#include <string.h>

static void model_value(uint32_t node, JuiBytes path, JuiValue *value) {
    JuiEngine *engine = context_engine();
    uint32_t surface = jui_component_surface(&engine->tables, engine->frame.row[node]);
    jui_expr_at(&engine->data, jui_data_find(&engine->data, jui_data_root(&engine->data, surface), path), value);
}

static void argument_value(JuiBytes key, JuiValue *value) {
    JuiEngine *engine = context_engine();
    engine->expr.capture = true;
    JuiValue whole;
    context_slot_value(engine->call_node, engine->call_slot, &whole);
    engine->expr.capture = false;
    const JuiValue *arguments = engine->expr.called.length > 0 ? &engine->expr.arguments : &whole;
    JuiExprStore store = {&engine->expr, &engine->data};
    jui_expr_key_raw(&store, arguments, &key, value);
}

static bool pointed_path(uint32_t node, uint32_t reference, JuiBytes *path) {
    JuiBytes text = {0, 0};
    if (context_engine()->call_package == 0 || !context_reference_text(node, reference, &text)) {
        return false;
    }
    JuiValue argument;
    argument_value(text, &argument);
    bool absolute = argument.type == jui_type_string && argument.text.length > 0 && argument.text.bytes[0] == '/';
    *path = absolute ? argument.text : *path;
    return absolute;
}

void context_reference(uint32_t node, uint32_t reference, JuiValue *value) {
    JuiBytes text = {0, 0};
    memset(value, 0, sizeof *value);
    uint32_t base = reference & sdk_option_slot_mask;
    if (base == sdk_ref_argument_path) {
        if (pointed_path(node, reference, &text)) {
            model_value(node, text, value);
        }
        return;
    }
    if (!context_reference_text(node, reference, &text)) {
        return;
    }
    if (base == sdk_ref_model) {
        model_value(node, text, value);
    } else if (context_engine()->call_package != 0) {
        argument_value(text, value);
    }
}

bool context_target_path(uint32_t node, uint32_t target, JuiBytes *path) {
    if ((target & sdk_option_slot_mask) == sdk_ref_row) {
        return context_node(node) && context_row_path(target, path);
    }
    if ((target & sdk_option_slot_mask) == sdk_ref_argument_path) {
        return context_node(node) && pointed_path(node, target, path);
    }
    if ((target & sdk_option_slot_mask) != sdk_ref_model) {
        return context_slot_path(node, target, path);
    }
    return context_node(node) && context_reference_text(node, target, path) && path->length > 0 && path->bytes[0] == '/';
}

uint32_t sdk_argument(uint32_t text) {
    return sdk_ref_argument | text << sdk_option_index_shift;
}

uint32_t sdk_model(uint32_t text) {
    return sdk_ref_model | text << sdk_option_index_shift;
}

uint32_t sdk_argument_path(uint32_t text) {
    return sdk_ref_argument_path | text << sdk_option_index_shift;
}

static const SdkFunction *function_named(const SdkPackage *package, JuiBytes name) {
    for (uint32_t i = 0; package != 0 && i < package->function_count; i++) {
        JuiBytes text = {0, 0};
        bool known = context_text_of_package(package, package->functions[i].name, &text);
        if (known && text.length == name.length && memcmp(text.bytes, name.bytes, name.length) == 0) {
            return &package->functions[i];
        }
    }
    return 0;
}

static const SdkFunction *called_function(uint32_t node, uint32_t slot, bool *ready) {
    JuiEngine *engine = context_engine();
    engine->expr.capture = true;
    JuiValue arguments;
    context_slot_value(node, slot, &arguments);
    engine->expr.capture = false;
    JuiBytes name = engine->expr.called;
    uint32_t catalog = engine->expr.called_catalog;
    if (name.length == 0 || catalog >= records_cap_catalog) {
        return 0;
    }
    *ready = arguments.type == jui_type_object;
    return function_named(engine->packages[catalog], name);
}

bool context_call(uint32_t node, uint32_t slot) {
    JuiEngine *engine = context_engine();
    bool ready = false;
    const SdkFunction *function = engine->call_package == 0 && slot < sdk_slot_count ? called_function(node, slot, &ready) : 0;
    if (function == 0 || function->call == 0 || !ready) {
        return function != 0;
    }
    engine->call_package = engine->packages[engine->expr.called_catalog];
    engine->call_node = node;
    engine->call_slot = slot;
    uint32_t outer_catalog = engine->call_catalog;
    engine->call_catalog = engine->expr.called_catalog + jui_catalog_basic + 1;
    JuiEngine *outer = jui_frame_call_open(engine);
    uint32_t used = function->call(node);
    jui_frame_call_close(outer);
    (void)used;
    engine->call_package = 0;
    engine->call_catalog = outer_catalog;
    return true;
}
