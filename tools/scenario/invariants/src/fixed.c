#include "core/expr/expr.h"
#include "pass.h"

enum {
    fixed_slots = 32,
    fixed_reach = 2
};

static bool is_input(uint32_t role) {
    return role == sdk_role_textbox || role == sdk_role_checkbox || role == sdk_role_switch || role == sdk_role_slider || role == sdk_role_combobox ||
           role == sdk_role_radiogroup || role == sdk_role_date_time;
}

static bool names_path(JuiBytes program) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    JuiBytes path = {0, 0};
    uint32_t position = 0;
    bool single = records_program_op(program.bytes, program.length, 0, &instruction) && !records_program_op(program.bytes, program.length, 1, &instruction);
    return single && jui_expr_next_path(program, &position, &path) && path.length > 0;
}

static bool has_path(const Pass *pass, uint32_t node) {
    for (uint32_t slot = 0; slot < fixed_slots; slot++) {
        if (names_path(jui_component_field(&pass->engine->tables, pass->frame->row[node], slot))) {
            return true;
        }
    }
    return false;
}

static bool writes(const Pass *pass, uint32_t node) {
    uint32_t current = node;
    for (uint32_t depth = 0; depth < fixed_reach && pass_node(pass->frame, current); depth++) {
        if (has_path(pass, current)) {
            return true;
        }
        current = pass->frame->parent[current];
    }
    return false;
}

void rule_fixed(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        bool told = (entry->flags & (sdk_a11y_read_only | sdk_a11y_disabled)) != 0;
        if (is_input(entry->role) && !told && pass_target(frame, entry->node) && !writes(pass, entry->node)) {
            pass_found(pass, "fixed_input_told", entry->node, entry->role);
        }
    }
}
