#include "parts.h"

enum {
    export_chunk = 240,
    export_parts = 3,
    export_base = 10,
    export_wake = 1,
    export_name_bytes = 128,
    export_ext_bytes = 4,
    export_stem_bytes = export_name_bytes - export_ext_bytes,
    export_case_bit = 0x20u,
    export_cont_mask = 0xC0u,
    export_cont_tag = 0x80u
};

typedef struct {
    uint32_t row;
    uint32_t column;
    uint32_t chunk;
} TableSpot;

typedef struct {
    SdkNode node;
    uint32_t slot;
} TableField;

typedef struct {
    uint32_t skip;
    uint32_t seen;
} TableSink;

static const char extension[] = ".csv";
static uint8_t export_buffer[export_name_bytes];
static SdkTextSpan export_span;

static void emit(TableSink *sink, uint32_t byte) {
    if (sink->seen >= sink->skip && sink->seen - sink->skip < export_chunk) {
        (void)sdk_scratch_put(byte);
    }
    sink->seen++;
}

static TableField field_at(SdkNode grid, TableSpot spot) {
    SdkNode column = sdk_child(grid, spot.column);
    if (spot.row > 0) {
        TableField cell = {grid, table_row_ref(grid, table_data_row(grid, spot.row - 1), column)};
        return cell;
    }
    TableField title = {column, sdk_text_length(column, table_data_column_title) > 0 ? table_data_column_title : table_data_column_field};
    return title;
}

static uint32_t copy_chunk(TableField field, uint32_t offset, uint32_t *length) {
    export_span = (SdkTextSpan){export_buffer, export_name_bytes, offset};
    uint32_t total = sdk_text_copy(field.node, field.slot, &export_span);
    uint32_t left = offset < total ? total - offset : 0;
    *length = total;
    return left < export_name_bytes ? left : export_name_bytes;
}

static bool quoting(TableField field, uint32_t *length_out) {
    uint32_t offset = 0;
    uint32_t length = 0;
    do {
        uint32_t used = copy_chunk(field, offset, &length);
        for (uint32_t i = 0; i < used; i++) {
            if (table_csv_special(export_buffer[i])) {
                *length_out = length;
                return true;
            }
        }
        offset += used;
    } while (offset < length);
    *length_out = length;
    return false;
}

static void emit_byte(TableSink *sink, uint32_t byte, bool quoted) {
    if (quoted && byte == '"') {
        emit(sink, '"');
    }
    emit(sink, byte);
}

static void emit_chunk(TableSink *sink, uint32_t used, bool quoted) {
    for (uint32_t i = 0; i < used; i++) {
        emit_byte(sink, export_buffer[i], quoted);
    }
}

static void body(TableSink *sink, TableField field, bool quoted, uint32_t length) {
    uint32_t offset = 0;
    if (length <= export_name_bytes) {
        emit_chunk(sink, length, quoted);
        return;
    }
    while (offset == 0 || offset < length) {
        uint32_t used = copy_chunk(field, offset, &length);
        emit_chunk(sink, used, quoted);
        if (used == 0) {
            return;
        }
        offset += used;
    }
}

static uint32_t stream(TableField field, bool last, uint32_t skip) {
    TableSink sink = {skip, 0};
    uint32_t length = 0;
    bool quoted = quoting(field, &length);
    sdk_scratch_clear();
    if (quoted) {
        emit(&sink, '"');
    }
    body(&sink, field, quoted, length);
    if (quoted) {
        emit(&sink, '"');
    }
    if (last) {
        emit(&sink, '\r');
    }
    emit(&sink, last ? '\n' : ',');
    return sink.seen;
}

static bool step(SdkNode grid, TableSpot *spot) {
    bool last = spot->column + 1 >= sdk_child_count(grid);
    uint32_t total = stream(field_at(grid, *spot), last, spot->chunk * export_chunk);
    if (sdk_save_write(grid, sdk_ref_scratch) == 0) {
        return false;
    }
    spot->chunk = (spot->chunk + 1) * export_chunk < total ? spot->chunk + 1 : 0;
    if (spot->chunk == 0) {
        spot->row += last ? 1 : 0;
        spot->column = last ? 0 : spot->column + 1;
    }
    return true;
}

static void keep(SdkNode grid, TableSpot spot, bool going) {
    sdk_scratch_clear();
    if (going) {
        table_speak_number(spot.row);
        (void)sdk_scratch_put(' ');
        table_speak_number(spot.column);
        (void)sdk_scratch_put(' ');
        table_speak_number(spot.chunk);
    }
    sdk_write_text(grid, sdk_ref_local, sdk_ref_scratch);
}

static TableSpot kept(SdkNode grid) {
    uint32_t row = 0;
    uint32_t column = 0;
    uint32_t chunk = 0;
    uint32_t part = 0;
    uint32_t length = 0;
    uint32_t used = copy_chunk((TableField){grid, sdk_ref_local}, 0, &length);
    for (uint32_t i = 0; i < used; i++) {
        uint8_t byte = export_buffer[i];
        part += byte == ' ' ? 1 : 0;
        if (byte != ' ' && part == 0) {
            row = row * export_base + (byte - '0');
        } else if (byte != ' ' && part == 1) {
            column = column * export_base + (byte - '0');
        } else if (byte != ' ' && part == export_parts - 1) {
            chunk = chunk * export_base + (byte - '0');
        }
    }
    return (TableSpot){row, column, chunk};
}

static void pump(SdkNode grid, TableSpot spot) {
    uint32_t rows = table_row_count(grid) + 1;
    while (spot.row < rows && step(grid, &spot)) {
    }
    bool going = spot.row < rows;
    keep(grid, spot, going);
    if (going) {
        sdk_wake_after(grid, export_wake);
        return;
    }
    sdk_save_end();
}

void table_export_resume(SdkNode grid) {
    if (sdk_text_length(grid, sdk_ref_local) > 0) {
        pump(grid, kept(grid));
    }
}

static bool has_csv(const uint8_t *bytes, uint32_t length) {
    if (length < export_ext_bytes || bytes[length - export_ext_bytes] != '.') {
        return false;
    }
    for (uint32_t i = 1; i < export_ext_bytes; i++) {
        if ((bytes[length - export_ext_bytes + i] | export_case_bit) != (uint8_t)extension[i]) {
            return false;
        }
    }
    return true;
}

static uint32_t trim_name(uint32_t length) {
    if (length <= export_stem_bytes || (length <= export_name_bytes && has_csv(export_buffer, length))) {
        return length;
    }
    uint32_t used = export_stem_bytes;
    while (used > 0 && (export_buffer[used] & export_cont_mask) == export_cont_tag) {
        used--;
    }
    return used;
}

static bool put_name(SdkNode node, uint32_t slot) {
    export_span = (SdkTextSpan){export_buffer, export_name_bytes, 0};
    uint32_t length = sdk_text_copy(node, slot, &export_span);
    uint32_t used = trim_name(length);
    if (used == 0 || (length == export_ext_bytes && has_csv(export_buffer, length))) {
        return false;
    }
    sdk_scratch_clear();
    for (uint32_t i = 0; i < used; i++) {
        (void)sdk_scratch_put(export_buffer[i]);
    }
    if (!has_csv(export_buffer, used)) {
        for (uint32_t i = 0; i < export_ext_bytes; i++) {
            (void)sdk_scratch_put((uint8_t)extension[i]);
        }
    }
    return true;
}

uint32_t table_export_csv(SdkNode node, uint32_t grid_text, uint32_t name_text) {
    SdkNode grid = sdk_node_named(node, sdk_argument(grid_text));
    if (grid == sdk_node_none || sdk_kind(grid) != table_data_grid || sdk_child_count(grid) == 0 || sdk_text_length(grid, sdk_ref_local) > 0) {
        return 0;
    }
    if (!put_name(node, sdk_argument(name_text)) && !put_name(node, sdk_argument(grid_text))) {
        return 0;
    }
    if (sdk_save_begin(node, sdk_ref_scratch, sdk_mime_csv) == 0) {
        return 0;
    }
    TableSpot start = {0, 0, 0};
    pump(grid, start);
    return 1;
}
