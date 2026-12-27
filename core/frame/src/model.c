#include "context.h"

static uint32_t content_clock;

void jui_frame_content_changed(JuiEngine *engine) {
    content_clock++;
    engine->content_revision = content_clock;
}

_Static_assert(records_kind_count <= 32, "every record kind has a bit");

void jui_frame_record_applied(JuiEngine *engine, uint32_t kind) {
    static const uint32_t unchanging = 1u << records_kind_hello | 1u << records_kind_commit | 1u << records_kind_action |
                                       1u << records_kind_pointer | 1u << records_kind_key | 1u << records_kind_text | 1u << records_kind_viewport |
                                       1u << records_kind_frame | 1u << records_kind_a11y_action | 1u << records_kind_log_append |
                                       1u << records_kind_answered;
    engine->frame.applied = true;
    jui_expr_forget(&engine->expr);
    if ((unchanging >> kind & 1u) == 0) {
        engine->tree_unsettled = true;
        jui_frame_content_changed(engine);
    }
}

static void data_changed(JuiEngine *engine, JuiDataStatus status) {
    if (status != jui_data_unchanged) {
        jui_frame_content_changed(engine);
    }
}

static JuiApplyStatus status_of(JuiDataStatus status) {
    switch (status) {
    case jui_data_ok:
    case jui_data_unchanged: return jui_apply_ok;
    case jui_data_full: return jui_apply_full;
    default: return jui_apply_data;
    }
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

static JuiBytes span_of(const RecordsHeader *header, RecordsSpan span) {
    JuiBytes bytes = {records_span_bytes(header, span), span.length};
    return bytes;
}

__attribute__((noinline, minsize)) static JuiApplyStatus finish_change(JuiEngine *engine, const JuiDataPlace *target, JuiDataStatus status) {
    if (status == jui_data_ok) {
        uint32_t length = target->length;
        if (target->list) {
            while (length > 0 && target->bytes[length - 1] != '/') {
                length--;
            }
            length -= length > 1 ? 1 : 0;
        }
        jui_tables_mark_raw(&engine->tables, target->surface, target->bytes, length);
    }
    data_changed(engine, status);
    return status_of(status);
}

static uint32_t declared_length(double number) {
    uint32_t length = 0;
    double rest = number;
    for (uint32_t bit = jui_data_length_cap; bit > 0; bit >>= 1) {
        if (rest >= bit) {
            length |= bit;
            rest -= bit;
        }
    }
    return length < jui_data_length_cap ? length : jui_data_length_cap;
}

JuiApplyStatus jui_frame_data_put(JuiEngine *engine, uint32_t surface, JuiBytes path, const JuiScalar *value) {
    if (!jui_surface_live(&engine->tables, surface)) {
        return jui_apply_integrity;
    }
    JuiDataPlace target = {surface, path.bytes, path.length, false};
    return finish_change(engine, &target, jui_data_put_at(&engine->data, &target, value));
}

JuiApplyStatus jui_frame_data_write(JuiEngine *engine, const RecordsDataWrite *record) {
    JuiScalar scalar = {kind_of(record->value), record->number > 0 || record->number < 0, {0, 0}, {0, 0}};
    if (!jui_surface_live(&engine->tables, record->surface) || scalar.kind == jui_kind_absent) {
        return scalar.kind == jui_kind_absent ? jui_apply_data : jui_apply_integrity;
    }
    if (scalar.kind == jui_kind_number && !jui_number_from_double(record->number, &scalar.number)) {
        return jui_apply_data;
    }
    scalar.number.scale = scalar.kind == jui_kind_array ? declared_length(record->number) : scalar.number.scale;
    scalar.text = span_of(&record->header, record->text);
    JuiDataPlace target = {record->surface, records_span_bytes(&record->header, record->path), record->path.length, (record->flags & 1u) != 0};
    return finish_change(engine, &target, jui_data_put_at(&engine->data, &target, &scalar));
}

__attribute__((minsize)) JuiApplyStatus jui_frame_data_delete(JuiEngine *engine, const RecordsDataDelete *record) {
    if (!jui_surface_live(&engine->tables, record->surface)) {
        return jui_apply_integrity;
    }
    JuiDataPlace target = {record->surface, records_span_bytes(&record->header, record->path), record->path.length, (record->flags & 1u) != 0};
    return finish_change(engine, &target, jui_data_remove_at(&engine->data, &target));
}
