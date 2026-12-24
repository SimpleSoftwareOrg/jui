#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/internal.h"
#include "conformance/tests/runner/route.h"
#include "core/eval/eval.h"

enum { entry_cap = 1024, constant_bytes = 65536 };

enum { phase_visit = 0, phase_finish = 1, phase_keyed = 2 };

typedef struct {
    uint32_t node;
    uint32_t phase;
} Entry;

typedef struct {
    Entry entries[entry_cap];
    uint32_t used;
    bool full;
} Walk;

static JuiData shadow;
static JuiExpr machine;
static RecordsProgramWriter writer;
static uint8_t program[records_program_header_bytes + records_cap_program_ops * sizeof(RecordsOp) + records_program_pool_bytes];
static uint8_t constant[constant_bytes];
static Walk walk;
static JuiExprStatus last_status;
typedef struct {
    RecordsFunctionCall call;
    uint8_t tail[records_cap_record_bytes];
} KeptCall;

static KeptCall kept;
static bool call_kept;
static uint8_t acted[records_cap_record_bytes];
static uint32_t acted_length;

const JuiData *runner_shadow_data(void) {
    return &shadow;
}

void runner_shadow_open(void) {
    jui_data_init(&shadow);
    jui_eval_regex_set(regex_package());
    last_status = jui_expr_ok;
    call_kept = false;
    acted_length = 0;
}

const RecordsFunctionCall *runner_shadow_call(void) {
    return call_kept ? &kept.call : NULL;
}

static void keep_call(const RecordsHeader *header) {
    call_kept = header->length <= sizeof kept;
    if (call_kept) {
        memcpy(&kept, header, header->length);
    }
}

static JuiBytes span_of(const RecordsHeader *header, RecordsSpan span) {
    JuiBytes bytes = {records_span_bytes(header, span), span.length};
    return bytes;
}

static JuiKind kind_of(uint32_t value) {
    switch (value) {
    case records_value_null: return jui_kind_null;
    case records_value_boolean: return jui_kind_bool;
    case records_value_number: return jui_kind_number;
    case records_value_string: return jui_kind_string;
    case records_value_object: return jui_kind_object;
    case records_value_array: return jui_kind_array;
    default: return jui_kind_absent;
    }
}

static void shadow_write(const RecordsDataWrite *record) {
    JuiScalar scalar = {kind_of(record->value), record->number > 0 || record->number < 0, {0, 0}, span_of(&record->header, record->text)};
    if (scalar.kind == jui_kind_absent || (scalar.kind == jui_kind_number && !jui_number_from_double(record->number, &scalar.number))) {
        return;
    }
    scalar.number.scale = scalar.kind == jui_kind_array ? 0 : scalar.number.scale;
    if (jui_data_put(&shadow, record->surface, span_of(&record->header, record->path), &scalar) == jui_data_full) {
        runner.model.refused++;
    }
}

static void shadow_delete(const RecordsDataDelete *record) {
    if (jui_data_remove(&shadow, record->surface, span_of(&record->header, record->path)) == jui_data_full) {
        runner.model.refused++;
    }
}

static void keep_action(const RecordsProperty *record) {
    JuiBytes text = span_of(&record->header, record->text);
    if ((record->flags & records_property_action) != 0 && text.length <= sizeof acted) {
        memcpy(acted, text.bytes, text.length);
        acted_length = text.length;
    }
}

static void shadow_apply(const void *view) {
    const RecordsHeader *header = view;
    const RecordsSurfaceDelete *surface = view;
    if (header->kind == records_kind_surface_create && surface->surface < records_cap_surface) {
        jui_data_close(&shadow, surface->surface);
        runner.model.refused += jui_data_open(&shadow, surface->surface) == jui_data_ok ? 0 : 1;
    } else if (header->kind == records_kind_surface_delete && surface->surface < records_cap_surface) {
        jui_data_close(&shadow, surface->surface);
    } else if (header->kind == records_kind_data_write) {
        shadow_write(view);
    } else if (header->kind == records_kind_data_delete) {
        shadow_delete(view);
    } else if (header->kind == records_kind_function_call) {
        keep_call(header);
    } else if (header->kind == records_kind_property) {
        keep_action(view);
    }
}

void runner_shadow_fold(const uint8_t *records, uint32_t length) {
    uint32_t place = 0;
    while (place < length) {
        uint32_t size = records_check(records + place, length - place);
        if (size == 0) {
            return;
        }
        shadow_apply(records + place);
        place += size;
    }
}

static VTree *tree_of(void) {
    return &runner.model.tree;
}

static uint32_t text_member(uint32_t node, const char *key) {
    uint32_t member = vtree_member(tree_of(), node, vtree_cstring(key));
    return member != 0 && tree_of()->kind[member] == vtree_string ? member : 0;
}

bool runner_expression(uint32_t node) {
    VTree *tree = tree_of();
    bool object = node != 0 && tree->kind[node] == vtree_object;
    return object && (text_member(node, "@path") != 0 || text_member(node, "@call") != 0 ||
                      vtree_member(tree, node, vtree_cstring("@concat")) != 0);
}

static void push(uint32_t node, uint32_t phase) {
    if (walk.used == entry_cap) {
        walk.full = true;
        return;
    }
    walk.entries[walk.used].node = node;
    walk.entries[walk.used].phase = phase;
    walk.used++;
}

static void push_children(uint32_t node, uint32_t phase) {
    for (uint32_t child = tree_of()->last[node]; child != 0; child = tree_of()->prev[child]) {
        push(child, phase);
    }
}

static void emit_text(uint32_t code, uint32_t node) {
    VText text = vtree_text(tree_of(), node);
    records_program_text(&writer, code, text.bytes, text.length);
}

static void emit_scalar(uint32_t node) {
    switch (tree_of()->kind[node]) {
    case vtree_true: records_program_emit(&writer, records_op_true, 0, 0); break;
    case vtree_false: records_program_emit(&writer, records_op_false, 0, 0); break;
    case vtree_number: records_program_number(&writer, tree_of()->number[node]); break;
    case vtree_string: emit_text(records_op_string, node); break;
    default: records_program_emit(&writer, records_op_null, 0, 0); break;
    }
}

static bool index_call(uint32_t node) {
    VText name = vtree_text(tree_of(), text_member(node, "@call"));
    return vtree_same_text(name, vtree_cstring("@index"));
}

static void open_call(uint32_t node) {
    uint32_t args = vtree_member(tree_of(), node, vtree_cstring("args"));
    push(node, phase_finish);
    if (!index_call(node)) {
        push(args != 0 ? args : 0, phase_visit);
        return;
    }
    uint32_t offset = vtree_member(tree_of(), args, vtree_cstring("offset"));
    if (offset != 0) {
        push(offset, phase_visit);
    } else {
        records_program_number(&writer, 0);
    }
}

static void open_object(uint32_t node) {
    uint32_t concat = vtree_member(tree_of(), node, vtree_cstring("@concat"));
    if (text_member(node, "@path") != 0) {
        emit_text(records_op_path, text_member(node, "@path"));
    } else if (text_member(node, "@call") != 0) {
        open_call(node);
    } else if (concat != 0) {
        push(node, phase_finish);
        push_children(concat, phase_visit);
    } else {
        push(node, phase_finish);
        push_children(node, phase_keyed);
    }
}

static void visit(uint32_t node) {
    VTree *tree = tree_of();
    if (node == 0) {
        records_program_emit(&writer, records_op_object, 0, 0);
    } else if (tree->kind[node] == vtree_object) {
        open_object(node);
    } else if (tree->kind[node] == vtree_array) {
        push(node, phase_finish);
        push_children(node, phase_visit);
    } else {
        emit_scalar(node);
    }
}

static void finish(uint32_t node) {
    VTree *tree = tree_of();
    uint32_t concat = vtree_member(tree, node, vtree_cstring("@concat"));
    if (tree->kind[node] == vtree_array) {
        records_program_emit(&writer, records_op_list, tree->count[node], 0);
    } else if (text_member(node, "@call") != 0 && index_call(node)) {
        records_program_emit(&writer, records_op_index, 0, 0);
    } else if (text_member(node, "@call") != 0) {
        emit_text(records_op_call, text_member(node, "@call"));
    } else if (concat != 0) {
        records_program_emit(&writer, records_op_concat, tree->count[concat], 0);
    } else {
        records_program_emit(&writer, records_op_object, tree->count[node], 0);
    }
}

static void keyed(uint32_t node) {
    VText key = vtree_key(tree_of(), node);
    records_program_text(&writer, records_op_string, key.bytes, key.length);
    visit(node);
}

static uint32_t compile(uint32_t expression) {
    records_program_reset(&writer);
    walk.used = 0;
    walk.full = false;
    push(expression, phase_visit);
    while (walk.used > 0 && !walk.full) {
        walk.used--;
        Entry entry = walk.entries[walk.used];
        if (entry.phase == phase_finish) {
            finish(entry.node);
        } else if (entry.phase == phase_keyed) {
            keyed(entry.node);
        } else {
            visit(entry.node);
        }
    }
    return walk.full ? 0 : records_program_finish(&writer, program, sizeof program);
}

bool runner_evaluation_error(VText *reason) {
    JuiBytes text = jui_eval_reason();
    reason->bytes = text.bytes;
    reason->length = text.length;
    return last_status == jui_expr_type_error || last_status == jui_expr_unknown_function || last_status == jui_expr_no_template;
}

uint32_t runner_evaluate(uint32_t surface, uint32_t expression, uint32_t *value) {
    uint32_t length = compile(expression);
    JuiValue result;
    *value = 0;
    if (length == 0 || surface >= records_cap_surface) {
        last_status = jui_expr_invalid;
        return runner_fail("cannot compile a property for evaluation", "");
    }
    JuiExprInput input = {{program, length}, &shadow, jui_data_root(&shadow, surface), jui_expr_no_item};
    last_status = jui_eval(&machine, input, &result);
    if (last_status != jui_expr_ok) {
        return outcome_fail;
    }
    JuiSpace space = {constant, sizeof constant};
    uint32_t size = jui_expr_constant(&machine, &shadow, result, space);
    *value = size == 0 ? 0 : model_program_bytes(&runner.model, constant, size);
    return *value != 0 ? outcome_pass : runner_fail("cannot read an evaluated value", "");
}

uint32_t runner_payload(const RunnerScope *scope, JuiBytes *payload) {
    if (acted_length == 0 || scope->surface >= records_cap_surface) {
        return runner_fail("no action program to dispatch", "");
    }
    uint32_t root = jui_data_root(&shadow, scope->surface);
    JuiBytes path = {scope->path.bytes, scope->path.length};
    uint32_t context = path.length > 0 ? jui_data_find(&shadow, root, path) : root;
    JuiExprInput input = {{acted, acted_length}, &shadow, context, scope->item};
    JuiValue result;
    last_status = jui_eval(&machine, input, &result);
    JuiSpace space = {constant, sizeof constant};
    payload->bytes = constant;
    payload->length = last_status == jui_expr_ok ? jui_expr_constant(&machine, &shadow, result, space) : 0;
    return payload->length > 0 ? outcome_pass : runner_fail("the action did not evaluate to a payload", "");
}
