#include <string.h>

#include "conformance/tests/runner/nodes.h"
#include "core/eval/eval.h"
#include "core/frame/scroll.h"

enum {
    tap_record_bytes = 128,
    tap_viewport_width = 1024,
    tap_viewport_height = 768,
    increment_fn = 0,
    increment_path = 1,
    increment_texts = 2
};

static uint32_t tap_sequence;
static uint64_t tap_time;
static _Alignas(8) uint8_t tap_bytes[tap_record_bytes];
static bool register_increment;
static bool increment_registered;
static const char *const counter_texts[] = {"incrementCounter", "path"};

static bool read_arguments(JuiEngine *engine, JuiValue *arguments) {
    uint32_t caller = engine->call_node;
    uint32_t row = engine->frame.row[caller];
    uint32_t item = engine->frame.index[caller];
    JuiExprInput input = {jui_component_field(&engine->tables, row, engine->call_slot), &engine->data, engine->frame.context[caller],
                          item == jui_row_none ? 0 : item};
    JuiRoute route = {jui_component_surface(&engine->tables, row), RECORDS_NONE, 0, false, true, false, 0, jui_route_all_remote,
                      &engine->routing.names, &engine->routing};
    engine->expr.capture = true;
    JuiRouted routed = jui_eval_route(&engine->expr, input, &route, arguments);
    engine->expr.capture = false;
    if (routed.state != jui_routed_value) {
        return false;
    }
    *arguments = engine->expr.called.length > 0 ? engine->expr.arguments : *arguments;
    return true;
}

static int32_t increment_delta(JuiEngine *engine) {
    static const uint8_t step_name[] = "step";
    static const uint8_t amount_name[] = "amount";
    JuiValue arguments;
    memset(&arguments, 0, sizeof arguments);
    if (!read_arguments(engine, &arguments)) {
        return 0;
    }
    JuiValue step = jui_expr_key(&engine->expr, &engine->data, arguments, (JuiBytes){step_name, sizeof step_name - 1});
    if (step.type != jui_type_absent && step.type != jui_type_null) {
        return jui_expr_integer(step);
    }
    JuiValue amount = jui_expr_key(&engine->expr, &engine->data, arguments, (JuiBytes){amount_name, sizeof amount_name - 1});
    if (amount.type != jui_type_absent && amount.type != jui_type_null) {
        return jui_expr_integer(amount);
    }
    return 1;
}

static uint32_t increment_call(SdkNode node) {
    uint32_t counter = sdk_argument_path(increment_path);
    int32_t delta = increment_delta(nodes_engine());
    sdk_write_number(node, counter, sdk_number(node, counter) + delta);
    return 1;
}

static const SdkFunction counter_functions[] = {{increment_fn, increment_call}};
static SdkPackage counter_package = {
    .abi_hash = sdk_abi_hash, .function_count = 1, .functions = counter_functions, .text_count = increment_texts, .texts = counter_texts};

void nodes_tap_reset(void) {
    tap_sequence = 1;
    tap_time = 0;
    register_increment = false;
    increment_registered = false;
}

void nodes_increment(bool enabled) {
    register_increment = enabled;
}

void nodes_announce_increment(const RecordsCatalog *catalog) {
    JuiEngine *engine = nodes_engine();
    uint32_t slot = catalog->catalog;
    bool basic = slot < records_cap_catalog && engine->catalog_of[slot] == jui_catalog_basic;
    if (register_increment && !increment_registered && basic && jui_low_half(catalog->catalog_hash) != 0) {
        counter_package.catalog_hash = jui_low_half(catalog->catalog_hash);
        increment_registered = jui_engine_register(engine, &counter_package) == jui_package_ok;
    }
}

static void open_tap_record(RecordsWriter *writer) {
    records_writer_open(writer, tap_bytes, sizeof tap_bytes, tap_sequence);
    tap_sequence++;
}

static JuiBytes write_viewport(RecordsWriter *writer) {
    RecordsViewport *record = records_writer_start(writer, records_kind_viewport, 0);
    if (record == NULL) {
        return (JuiBytes){NULL, 0};
    }
    record->width = tap_viewport_width;
    record->height = tap_viewport_height;
    record->scale = jui_scale_unit;
    return (JuiBytes){tap_bytes, records_writer_finish(writer)};
}

bool nodes_ensure_viewport(void) {
    JuiEngine *engine = nodes_engine();
    if (engine->viewport != 0) {
        return true;
    }
    RecordsWriter writer;
    open_tap_record(&writer);
    JuiBytes bytes = write_viewport(&writer);
    if (bytes.length == 0 || jui_engine_apply(engine, bytes) != jui_apply_ok) {
        return false;
    }
    nodes_settle();
    return true;
}

static void pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsWriter writer;
    open_tap_record(&writer);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, 0);
    if (record == NULL) {
        return;
    }
    record->phase = phase;
    record->pos_x = (int32_t)(left * jui_pointer_unit);
    record->pos_y = (int32_t)(top * jui_pointer_unit);
    record->time = tap_time;
    JuiBytes bytes = {tap_bytes, records_writer_finish(&writer)};
    (void)jui_engine_apply(nodes_engine(), bytes);
}

bool nodes_tap(uint32_t node) {
    JuiEngine *engine = nodes_engine();
    if (engine->viewport == 0 || !nodes_occupies(node)) {
        return false;
    }
    uint32_t raw = nodes_raw(node);
    const JuiFrame *frame = &engine->frame;
    uint32_t left = sdk_left(frame->point[raw]) + sdk_width(frame->size[raw]) / 2;
    uint32_t top = sdk_top(frame->point[raw]) + sdk_height(frame->size[raw]) / 2;
    tap_time = (engine->clock > tap_time ? engine->clock : tap_time) + jui_shown_us;
    pointer(records_pointer_down, left, top);
    pointer(records_pointer_up, left, top);
    nodes_settle();
    return true;
}
