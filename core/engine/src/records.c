#include "shown.h"

#include <string.h>

#include "core/components/basic/basic.h"
#include "core/eval/eval.h"

_Static_assert(jui_row_cap >= records_cap_component_row, "the components told to the agent have a row each");
_Static_assert(jui_data_node_cap > records_cap_data_node, "a value is written before the one it replaces is freed");
_Static_assert(jui_row_arena_capacity >= records_cap_property_bytes, "the bytes told to the agent fit the components' store");
_Static_assert(jui_row_block_cap == records_cap_component_bytes, "the bytes told to the agent are a row's");
_Static_assert(jui_data_arena_capacity == records_cap_data_bytes, "the bytes told to the agent are the store's");

static const uint8_t root_identifier[] = "root";

__attribute__((noinline)) static JuiApplyStatus from_tables(JuiTablesStatus status) {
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
    uint32_t chosen = catalog_for(engine, record->catalog, jui_span_bytes(&record->header, record->catalog_id));
    JuiApplyStatus status = from_tables(jui_surface_create(&engine->tables, record->surface, chosen));
    if (status != jui_apply_ok) {
        return status;
    }
    if (jui_data_open(&engine->data, record->surface) != jui_data_ok) {
        jui_surface_delete(&engine->tables, record->surface);
        return jui_apply_full;
    }
    engine->surface = record->surface;
    notice_forget(engine, record->surface);
    return jui_apply_ok;
}

static JuiApplyStatus surface_metadata(JuiEngine *engine, const RecordsSurfaceMetadata *record) {
    return from_tables(jui_surface_set_metadata(&engine->tables, record->surface, jui_span_bytes(&record->header, record->metadata)));
}

__attribute__((noinline, minsize)) static uint32_t any_surface(const JuiTables *tables) {
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        if (jui_surface_live(tables, surface)) {
            return surface;
        }
    }
    return jui_row_none;
}

static void clear_active_surface(JuiEngine *engine, uint32_t surface) {
    if (engine->surface == surface) {
        parts_page_gone(engine);
        shown_gone(engine);
        notice_forget(engine, surface);
        engine->surface = any_surface(&engine->tables);
    }
}

static JuiApplyStatus surface_delete(JuiEngine *engine, const RecordsSurfaceDelete *record) {
    if (!jui_surface_live(&engine->tables, record->surface)) {
        return jui_apply_integrity;
    }
    shown_replaced(engine, record->surface);
    jui_frame_item_states_forget(engine, record->surface);
    jui_frame_local_texts_forget(engine, record->surface);
    jui_frame_awaits_forget(engine, record->surface, jui_row_none);
    jui_log_forget(&engine->logs, record->surface);
    jui_surface_delete(&engine->tables, record->surface);
    jui_data_close(&engine->data, record->surface);
    jui_eval_route_forget(&engine->routing, record->surface);
    jui_frame_history_forget(engine, record->surface);
    jui_frame_typed_end(engine, jui_row_none);
    clear_active_surface(engine, record->surface);
    return jui_apply_ok;
}

static void note_press_moved(JuiEngine *engine, const JuiDefinition *definition) {
    uint32_t row = jui_component_row(&engine->tables, definition->slot);
    bool down = engine->press.active || engine->press.armed;
    if (down && row != jui_row_none && row == engine->press.place.row) {
        if (jui_component_kind(&engine->tables, row) != definition->kind || jui_component_catalog(&engine->tables, row) != definition->catalog) {
            engine->meant.unseen = true;
        }
    }
}

static JuiApplyStatus component(JuiEngine *engine, const RecordsComponent *record) {
    JuiBytes identifier = jui_span_bytes(&record->header, record->component_id);
    uint32_t chosen = record->catalog < records_cap_catalog ? engine->catalog_of[record->catalog] : jui_catalog_count;
    JuiDefinition definition = {record->surface, record->component, jui_catalog_basic, 0, false, 0};
    definition.catalog = chosen == jui_catalog_count ? jui_surface_catalog(&engine->tables, record->surface) : chosen;
    bool basic = definition.catalog == jui_catalog_basic;
    definition.kind = basic ? parts_kind_named(jui_span_bytes(&record->header, record->type_name)) : record->type;
    definition.id_hash = jui_bytes_hash(identifier);
    definition.root = identifier.length + 1 == sizeof root_identifier && memcmp(identifier.bytes, root_identifier, identifier.length) == 0;
    uint32_t row = jui_row_none;
    note_press_moved(engine, &definition);
    jui_frame_moved_states_forget(engine, record->component, record->surface);
    jui_frame_awaits_moved(engine, &definition);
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

static void note_event(JuiEngine *engine, const RecordsProperty *record, uint32_t row, uint32_t slot) {
    if ((record->flags & records_property_event) != 0 && jui_component_event(&engine->tables, row) == 0) {
        jui_component_note(&engine->tables, row, (slot + 1) << jui_note_event_shift);
    }
}

static JuiApplyStatus property(JuiEngine *engine, const RecordsProperty *record) {
    uint32_t row = row_of(engine, record->surface, record->component);
    if (row == jui_row_none) {
        return jui_apply_integrity;
    }
    bool basic = jui_component_catalog(&engine->tables, row) == jui_catalog_basic;
    PropertyInput input = {basic ? jui_component_kind(&engine->tables, row) : jui_basic_kind_count, jui_span_bytes(&record->header, record->key_name),
                           record->value, record->number, jui_span_bytes(&record->header, record->text)};
    uint32_t slot = basic ? parts_slot_named(input.kind, input.key) : parts_min(record->key, sdk_slot_count);
    slot = accessibility_key(input.key) ? jui_field_accessibility : slot;
    if (slot == sdk_slot_count) {
        return jui_apply_ok;
    }
    JuiBytes program = property_program(engine, row, &input);
    if (program.length == 0) {
        return jui_apply_expression;
    }
    note_event(engine, record, row, slot);
    return from_tables(jui_component_set(&engine->tables, row, slot, program));
}

static uint32_t location_key(const RecordsChildren *record) {
    JuiBytes name = jui_span_bytes(&record->header, record->key_name);
    return name.length > 0 ? jui_bytes_hash(name) : record->key;
}

static JuiApplyStatus template_children(JuiEngine *engine, uint32_t row, const RecordsChildren *record) {
    JuiBytes path = jui_span_bytes(&record->header, record->path);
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
    JuiChildLocation location = {location_key(record), jui_span_bytes(&record->header, record->list)};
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
    (void)jui_eval_route_settle(&engine->routing, view);
    return jui_apply_ok;
}

static JuiApplyStatus agent_write(JuiEngine *engine, const RecordsDataWrite *write) {
    jui_eval_route_touch(&engine->routing, write->surface);
    const RecordsDataWrite *kept = jui_frame_typed(engine, write, false);
    if (kept == write) {
        jui_frame_history_forget(engine, write->surface);
        jui_frame_agent_wrote(engine, write->surface, jui_span_bytes(&write->header, write->path));
    }
    return jui_frame_data_write(engine, kept);
}

static JuiApplyStatus data_record(JuiEngine *engine, const void *view, uint32_t kind) {
    if (!engine->data_unsettled) {
        jui_frame_editor_note(engine);
    }
    jui_frame_typed_note(engine);
    engine->data_unsettled = true;
    if (kind == records_kind_data_write) {
        return agent_write(engine, view);
    }
    const RecordsDataDelete *erase = view;
    jui_eval_route_touch(&engine->routing, erase->surface);
    jui_frame_history_forget(engine, erase->surface);
    jui_frame_agent_wrote(engine, erase->surface, jui_span_bytes(&erase->header, erase->path));
    return jui_frame_data_delete(engine, erase);
}

static JuiApplyStatus answered(JuiEngine *engine, const RecordsAnswered *record) {
    bool newer = engine->answered == 0 || record->input - engine->answered <= INT32_MAX;
    if (newer) {
        engine->answered = record->input;
    }
    return jui_apply_ok;
}

uint32_t jui_engine_answered(const JuiEngine *engine) {
    return engine->answered;
}

static JuiApplyStatus model_record(JuiEngine *engine, const void *view, uint32_t kind) {
    if (kind == records_kind_log_append) {
        return apply_log(engine, view);
    }
    if (kind == records_kind_answered) {
        return answered(engine, view);
    }
    if (kind == records_kind_function_call || kind == records_kind_function_result) {
        return function_record(engine, view, kind);
    }
    if (kind == records_kind_surface_metadata) {
        return surface_metadata(engine, view);
    }
    return kind == records_kind_data_write || kind == records_kind_data_delete ? data_record(engine, view, kind) : convert_input(engine, view, kind);
}

JuiApplyStatus record_applied(JuiEngine *engine, const void *view, uint32_t kind) {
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
