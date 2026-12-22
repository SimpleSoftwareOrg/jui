#ifdef JUI_FRAME_COST
#define _POSIX_C_SOURCE 200809L
#endif
#include "parts.h"

#include <string.h>

#include "core/components/basic/basic.h"
#include "core/eval/eval.h"
#include "core/host/host.h"
#include "core/frame/window.h"

static const uint8_t root_identifier[] = "root";
static const uint32_t location_basis = 2166136261u;
static const uint32_t location_prime = 16777619u;
static const uint32_t tab_rounds = 4;

static JuiBytes span_of(const RecordsHeader *header, RecordsSpan span) {
    JuiBytes bytes = {records_span_bytes(header, span), span.length};
    return bytes;
}

static JuiApplyStatus from_tables(JuiTablesStatus status) {
    switch (status) {
    case jui_tables_ok: return jui_apply_ok;
    case jui_tables_full: return jui_apply_full;
    case jui_tables_unknown_catalog: return jui_apply_catalog;
    case jui_tables_exists:
    case jui_tables_missing: return jui_apply_integrity;
    default: return jui_apply_malformed;
    }
}

static uint32_t catalog_for(const JuiEngine *engine, uint32_t slot, JuiBytes name) {
    if (slot < records_cap_catalog && engine->catalog_of[slot] != jui_catalog_count) {
        return engine->catalog_of[slot];
    }
    return parts_catalog_named(name);
}

static JuiApplyStatus surface_create(JuiEngine *engine, const RecordsSurfaceCreate *record) {
    uint32_t chosen = catalog_for(engine, record->catalog, span_of(&record->header, record->catalog_id));
    JuiApplyStatus status = from_tables(jui_surface_create(&engine->tables, record->surface, chosen));
    if (status != jui_apply_ok) {
        return status;
    }
    if (jui_data_open(&engine->data, record->surface) != jui_data_ok) {
        jui_surface_delete(&engine->tables, record->surface);
        return jui_apply_full;
    }
    engine->surface = record->surface;
    return jui_apply_ok;
}

static JuiApplyStatus surface_metadata(JuiEngine *engine, const RecordsSurfaceMetadata *record) {
    return from_tables(jui_surface_set_metadata(&engine->tables, record->surface, span_of(&record->header, record->metadata)));
}

static uint32_t any_surface(const JuiTables *tables) {
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        if (jui_surface_live(tables, surface)) {
            return surface;
        }
    }
    return jui_row_none;
}

static JuiApplyStatus surface_delete(JuiEngine *engine, const RecordsSurfaceDelete *record) {
    if (!jui_surface_live(&engine->tables, record->surface)) {
        return jui_apply_integrity;
    }
    jui_frame_item_states_forget(engine, record->surface);
    jui_frame_local_texts_forget(engine, record->surface);
    jui_log_forget(&engine->logs, record->surface);
    jui_surface_delete(&engine->tables, record->surface);
    jui_data_close(&engine->data, record->surface);
    jui_eval_route_forget(&engine->routing, record->surface);
    jui_frame_history_forget(engine, record->surface);
    engine->surface = engine->surface == record->surface ? any_surface(&engine->tables) : engine->surface;
    return jui_apply_ok;
}

static JuiApplyStatus component(JuiEngine *engine, const RecordsComponent *record) {
    JuiBytes identifier = span_of(&record->header, record->component_id);
    uint32_t chosen = record->catalog < records_cap_catalog ? engine->catalog_of[record->catalog] : jui_catalog_count;
    JuiDefinition definition = {record->surface, record->component, jui_catalog_basic, 0, false, 0};
    definition.catalog = chosen == jui_catalog_count ? jui_surface_catalog(&engine->tables, record->surface) : chosen;
    bool basic = definition.catalog == jui_catalog_basic;
    definition.kind = basic ? parts_kind_named(span_of(&record->header, record->type_name)) : record->type;
    definition.id_hash = jui_tables_hash(identifier);
    definition.root = identifier.length + 1 == sizeof root_identifier && memcmp(identifier.bytes, root_identifier, identifier.length) == 0;
    uint32_t row = jui_row_none;
    return from_tables(jui_component_define(&engine->tables, &definition, &row));
}

static uint32_t row_of(const JuiEngine *engine, uint32_t surface, uint32_t slot) {
    uint32_t row = jui_component_row(&engine->tables, slot);
    return row != jui_row_none && jui_component_surface(&engine->tables, row) == surface ? row : jui_row_none;
}

static bool accessibility_key(JuiBytes key) {
    return parts_accessibility_key(key) || parts_attribute_record(key);
}

static JuiBytes property_program(JuiEngine *engine, uint32_t row, const PropertyInput *input) {
    if (parts_attribute_record(input->key)) {
        return parts_attribute_program(engine, jui_component_field(&engine->tables, row, jui_field_accessibility), input);
    }
    return parts_property_program(engine, input);
}

static JuiApplyStatus property(JuiEngine *engine, const RecordsProperty *record) {
    uint32_t row = row_of(engine, record->surface, record->component);
    if (row == jui_row_none) {
        return jui_apply_integrity;
    }
    bool basic = jui_component_catalog(&engine->tables, row) == jui_catalog_basic;
    PropertyInput input = {basic ? jui_component_kind(&engine->tables, row) : jui_basic_kind_count, span_of(&record->header, record->key_name),
                           record->value, record->number, span_of(&record->header, record->text)};
    uint32_t keyed = record->key < sdk_slot_count ? record->key : sdk_slot_count;
    uint32_t slot = basic ? parts_slot_named(input.kind, input.key) : keyed;
    slot = accessibility_key(input.key) ? jui_field_accessibility : slot;
    if (slot == sdk_slot_count) {
        return jui_apply_ok;
    }
    JuiBytes program = property_program(engine, row, &input);
    if (program.length == 0) {
        return jui_apply_expression;
    }
    return from_tables(jui_component_set(&engine->tables, row, slot, program));
}

static uint32_t location_key(const RecordsChildren *record) {
    JuiBytes name = span_of(&record->header, record->key_name);
    uint32_t hash = name.length > 0 ? location_basis : record->key;
    for (uint32_t i = 0; i < name.length; i++) {
        hash = (hash ^ name.bytes[i]) * location_prime;
    }
    return hash;
}

static JuiApplyStatus template_children(JuiEngine *engine, uint32_t row, const RecordsChildren *record) {
    JuiBytes path = span_of(&record->header, record->path);
    uint32_t head = record->template;
    if (path.length > jui_payload_bytes - 1 - sizeof head) {
        return jui_apply_full;
    }
    engine->payload[0] = jui_children_tag_template;
    memcpy(engine->payload + 1, &head, sizeof head);
    memcpy(engine->payload + 1 + sizeof head, path.bytes, path.length);
    JuiBytes bytes = {engine->payload, 1 + sizeof head + path.length};
    return from_tables(jui_component_set(&engine->tables, row, jui_field_children, bytes));
}

static JuiTablesStatus mount_pending(JuiEngine *engine, uint32_t parent) {
    JuiBytes listed = jui_component_field(&engine->tables, parent, jui_field_children);
    JuiDefinition pending = {jui_component_surface(&engine->tables, parent), 0, jui_component_catalog(&engine->tables, parent), jui_kind_pending, false, 0};
    uint32_t count = jui_children_count(listed);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t row = jui_row_none;
        if (jui_children_at(listed, i, &pending.slot) && jui_component_row(&engine->tables, pending.slot) == jui_row_none) {
            JuiTablesStatus status = jui_component_define(&engine->tables, &pending, &row);
            if (status != jui_tables_ok) {
                return status;
            }
        }
    }
    return jui_tables_ok;
}

static JuiApplyStatus children(JuiEngine *engine, const RecordsChildren *record) {
    uint32_t row = row_of(engine, record->surface, record->component);
    if (row == jui_row_none) {
        return jui_apply_integrity;
    }
    if (record->template != RECORDS_NONE) {
        return template_children(engine, row, record);
    }
    JuiChildLocation location = {location_key(record), span_of(&record->header, record->list)};
    JuiChildBuffer buffer = {engine->payload, jui_payload_bytes};
    JuiTablesStatus status = jui_children_fit(&engine->tables, row, location, buffer);
    if (status == jui_tables_ok) {
        status = jui_children_merge(&engine->tables, row, location, buffer);
    }
    if (status == jui_tables_ok) {
        status = mount_pending(engine, row);
    }
    return from_tables(status);
}

static JuiApplyStatus function_record(JuiEngine *engine, const void *view, uint32_t kind) {
    if (kind == records_kind_function_call) {
        return jui_eval_rpc(&engine->expr, &engine->data, view, &engine->writer) > 0 ? jui_apply_ok : jui_apply_full;
    }
    jui_eval_route_settle(&engine->routing, view);
    return jui_apply_ok;
}

static JuiApplyStatus data_record(JuiEngine *engine, const void *view, uint32_t kind) {
    if (kind == records_kind_data_write) {
        const RecordsDataWrite *write = view;
        jui_eval_route_touch(&engine->routing, write->surface);
        jui_frame_history_forget(engine, write->surface);
        return jui_frame_data_write(engine, write);
    }
    const RecordsDataDelete *erase = view;
    jui_eval_route_touch(&engine->routing, erase->surface);
    jui_frame_history_forget(engine, erase->surface);
    return jui_frame_data_delete(engine, erase);
}

static void log_place_forget(JuiEngine *engine, const RecordsLogAppend *record) {
    uint32_t row = jui_component_row(&engine->tables, record->component);
    if ((record->flags & records_log_clear) != 0 && jui_component_surface(&engine->tables, row) == record->surface) {
        jui_component_set_state(&engine->tables, row, 0);
    }
}

static JuiApplyStatus log_append(JuiEngine *engine, const RecordsLogAppend *record) {
    if (!jui_surface_live(&engine->tables, record->surface)) {
        return jui_apply_integrity;
    }
    JuiLogStatus status = jui_log_append(&engine->logs, record);
    if (status == jui_log_full) {
        return jui_apply_full;
    }
    if (status == jui_log_ok) {
        log_place_forget(engine, record);
    }
    return status == jui_log_ok ? jui_apply_ok : jui_apply_malformed;
}

static JuiApplyStatus model_record(JuiEngine *engine, const void *view, uint32_t kind) {
    if (kind == records_kind_log_append) {
        return log_append(engine, view);
    }
    if (kind == records_kind_function_call || kind == records_kind_function_result) {
        return function_record(engine, view, kind);
    }
    if (kind == records_kind_surface_metadata) {
        return surface_metadata(engine, view);
    }
    return kind == records_kind_data_write || kind == records_kind_data_delete ? data_record(engine, view, kind) : convert_input(engine, view, kind);
}

static JuiApplyStatus protocol_record(JuiEngine *engine, const void *view, uint32_t kind) {
    switch (kind) {
    case records_kind_hello: return records_hello_matches(view) ? jui_apply_ok : jui_apply_malformed;
    case records_kind_commit: return jui_apply_ok;
    case records_kind_catalog: return catalogs_announce(engine, view);
    case records_kind_surface_create: return surface_create(engine, view);
    case records_kind_surface_delete: return surface_delete(engine, view);
    case records_kind_component: return component(engine, view);
    case records_kind_property: return property(engine, view);
    case records_kind_children: return children(engine, view);
    default: return model_record(engine, view, kind);
    }
}

static bool key_release(const void *view, uint32_t kind) {
    const RecordsKey *record = view;
    return kind == records_kind_key && record->phase != records_key_down;
}

static bool user_input(uint32_t kind) {
    return kind == records_kind_pointer || kind == records_kind_key || kind == records_kind_text;
}

static void frame_now(JuiEngine *engine);

static void note_input(JuiEngine *engine, const RecordsHeader *header) {
    bool user = user_input(header->kind);
    if (user && engine->input_unsettled) {
        frame_now(engine);
    }
    if (header->kind >= records_kind_pointer && header->kind != records_kind_log_append) {
        engine->input_cause = header->sequence;
    } else {
        engine->protocol_sequence = header->sequence;
    }
    jui_frame_enter(engine);
    engine->input_unsettled = engine->input_unsettled || user;
}

static bool record_aligned(const uint8_t *bytes) {
    uintptr_t address = 0;
    memcpy(&address, &bytes, sizeof address);
    return address % records_align == 0;
}

JuiApplyStatus jui_engine_apply(JuiEngine *engine, JuiBytes record) {
    if (!record_aligned(record.bytes)) {
        return jui_apply_malformed;
    }
    uint32_t length = records_check(record.bytes, record.length);
    if (length == 0 || length != record.length) {
        return jui_apply_malformed;
    }
    const void *view = record.bytes;
    const RecordsHeader *header = view;
    if (key_release(view, header->kind)) {
        return jui_apply_ok;
    }
    note_input(engine, header);
    return protocol_record(engine, view, header->kind);
}

static void focus_reset(JuiFocus *focus) {
    memset(focus, 0, sizeof *focus);
    focus->row = jui_row_none;
    focus->item = jui_row_none;
    focus->pressed_row = jui_row_none;
    focus->hover_row = jui_row_none;
    focus->hover_item = jui_row_none;
    focus->hover_at = sdk_hover_none;
}

static void host_records_reset(JuiEngine *engine) {
    memset(&engine->viewport_record, 0, sizeof engine->viewport_record);
    memset(&engine->preferences_record, 0, sizeof engine->preferences_record);
    memset(&engine->calls, 0, sizeof engine->calls);
    engine->calls.route.row = jui_row_none;
    jui_host_phone(false);
}

static void clear_pointer(JuiEngine *engine) {
    memset(&engine->item_states, 0, sizeof engine->item_states);
    memset(&engine->press_shown, 0, sizeof engine->press_shown);
    memset(&engine->capture, 0, sizeof engine->capture);
}

static void stores_init(JuiEngine *engine) {
    jui_tables_init(&engine->tables);
    jui_data_init(&engine->data);
    jui_log_init(&engine->logs);
}

void jui_engine_init(JuiEngine *engine) {
    stores_init(engine);
    memset(&engine->frame, 0, sizeof engine->frame);
    focus_reset(&engine->focus);
    catalogs_reset(engine);
    records_writer_open(&engine->writer, engine->outbox, jui_outbox_bytes, 1);
    engine->surface = jui_row_none;
    engine->viewport = 0;
    engine->primary_modifier = records_modifier_control;
    clear_pointer(engine);
    engine->scale = jui_scale_unit;
    engine->wall = 0;
    overlays_reset(engine);
    engine->input_cause = 0;
    engine->protocol_sequence = 0;
    host_records_reset(engine);
    window_reset(engine);
    jui_frame_package_windows_clear();
}

uint32_t jui_engine_take_requests(JuiEngine *engine) {
    uint32_t requests = engine->requests;
    engine->requests = 0;
    return requests;
}

static void route_flush(JuiEngine *engine) {
    JuiRouteError error;
    jui_eval_route_send(&engine->routing, &engine->writer, engine->protocol_sequence);
    while (jui_eval_route_error(&engine->routing, &error)) {
        RecordsError *record = records_writer_start(&engine->writer, records_kind_error, engine->protocol_sequence);
        if (record == 0) {
            return;
        }
        record->code = error.code;
        record->surface = error.surface;
        record->component = RECORDS_NONE;
        record->message = records_writer_tail(&engine->writer, error.message, error.message_length);
        records_writer_finish(&engine->writer);
    }
}

static bool focus_settled(JuiEngine *engine) {
    uint32_t row = engine->focus.row;
    uint32_t item = engine->focus.item;
    scopes_settle(engine);
    bool fixed = tab_fixup(engine);
    return fixed || engine->focus.row != row || engine->focus.item != item;
}

#ifdef JUI_FRAME_COST
#include <time.h>

enum {
    ns_per_sec = 1000000000
};

extern uint32_t jui_frame_coordinate_overflows;

static JuiFrameCost cost_state;
static uint64_t tab_started_ns;

JuiFrameCost *jui_frame_cost_state(void) {
    return &cost_state;
}

void jui_frame_cost_reset(void) {
    memset(&cost_state, 0, sizeof cost_state);
    jui_frame_coordinate_overflows = 0;
}

uint64_t frame_cost_now(void) {
    struct timespec moment;
    if (clock_gettime(CLOCK_MONOTONIC, &moment) != 0) {
        cost_state.clock_failures++;
        return 0;
    }
    return (uint64_t)moment.tv_sec * ns_per_sec + (uint64_t)moment.tv_nsec;
}

void frame_cost_hit_done(uint64_t started) {
    cost_state.hit_calls++;
    cost_state.hit_test_ns += frame_cost_now() - started;
}

void frame_cost_tab_start(void) {
    tab_started_ns = frame_cost_now();
}

void frame_cost_tab_end(void) {
    cost_state.tab_calls++;
    cost_state.tab_order_ns += frame_cost_now() - tab_started_ns;
}

void frame_cost_overflow(void) {
    cost_state.overflows++;
}

static void frame_cost_check_overflow(const JuiFrame *frame) {
    if (frame->nodes >= ((uint64_t)1 << JUI_ORDER_RANK_BITS) ||
        frame->target_count >= ((uint64_t)1 << JUI_ORDER_INDEX_BITS)) {
        frame_cost_overflow();
    }
}
#endif

static void rebuild(JuiEngine *engine) {
#ifdef JUI_FRAME_COST
    cost_state.rebuilds++;
    uint64_t started = frame_cost_now();
    build_frame(engine);
    cost_state.build_ns += frame_cost_now() - started;
#else
    build_frame(engine);
#endif
    passes_run(engine);
#ifdef JUI_FRAME_COST
    frame_cost_check_overflow(&engine->frame);
#endif
}

static void resume_tab(JuiEngine *engine) {
    for (uint32_t round = 0; round < tab_rounds && tab_resume(engine); round++) {
        rebuild(engine);
        scopes_settle(engine);
    }
}

static void reveal_caret(JuiEngine *engine) {
    if (scroll_reveal_caret(engine)) {
        rebuild(engine);
        scopes_settle(engine);
    }
}

void jui_engine_frame(JuiEngine *engine) {
    input_press_frame(engine);
#ifdef JUI_FRAME_COST
    uint64_t frame_started = frame_cost_now();
    frame_now(engine);
    cost_state.frame_ns += frame_cost_now() - frame_started;
#else
    frame_now(engine);
#endif
}

static bool scroll_clamped(const JuiFrame *frame) {
    bool clamped = false;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        clamped = clamped || frame->shift[frame->scrolls[i].node] > frame->scrolls[i].offset;
    }
    return clamped;
}

static void build_settled(JuiEngine *engine) {
    rebuild(engine);
    if (engine->overlay_evicted || scroll_clamped(&engine->frame)) {
        engine->overlay_evicted = false;
        rebuild(engine);
    }
    if (input_hover_again(engine)) {
        rebuild(engine);
    }
    if (focus_settled(engine)) {
        rebuild(engine);
        scopes_settle(engine);
    }
}

static void frame_now(JuiEngine *engine) {
    jui_frame_enter(engine);
    engine->input_unsettled = false;
    build_settled(engine);
    resume_tab(engine);
    route_flush(engine);
    reveal_caret(engine);
    engine->frame.digest = jui_frame_digest(&engine->frame);
    window_report(engine);
    jui_tables_clean(&engine->tables);
}
