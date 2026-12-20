#include "parts.h"

enum {
    export_chunk = 240,
    export_parts = 3,
    export_base = 10,
    export_wake = 1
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

static bool quoting(TableField field) {
    uint32_t index = 0;
    uint32_t byte = sdk_text_byte(field.node, field.slot, index);
    while (byte != sdk_byte_end && !table_csv_special(byte)) {
        index++;
        byte = sdk_text_byte(field.node, field.slot, index);
    }
    return byte != sdk_byte_end;
}

static void body(TableSink *sink, TableField field, bool quoted) {
    uint32_t index = 0;
    uint32_t byte = sdk_text_byte(field.node, field.slot, index);
    while (byte != sdk_byte_end) {
        if (quoted && byte == '"') {
            emit(sink, '"');
        }
        emit(sink, byte);
        index++;
        byte = sdk_text_byte(field.node, field.slot, index);
    }
}

static uint32_t stream(TableField field, bool last, uint32_t skip) {
    TableSink sink = {skip, 0};
    bool quoted = quoting(field);
    sdk_scratch_clear();
    if (quoted) {
        emit(&sink, '"');
    }
    body(&sink, field, quoted);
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

static void put_number(uint32_t value) {
    uint32_t scale = 1;
    while (value / scale >= export_base) {
        scale *= export_base;
    }
    for (; scale > 0; scale /= export_base) {
        (void)sdk_scratch_put('0' + value / scale % export_base);
    }
}

static void keep(SdkNode grid, TableSpot spot, bool going) {
    sdk_scratch_clear();
    if (going) {
        put_number(spot.row);
        (void)sdk_scratch_put(' ');
        put_number(spot.column);
        (void)sdk_scratch_put(' ');
        put_number(spot.chunk);
    }
    sdk_write_text(grid, sdk_ref_local, sdk_ref_scratch);
}

static TableSpot kept(SdkNode grid) {
    uint32_t parts[export_parts] = {0, 0, 0};
    uint32_t part = 0;
    uint32_t index = 0;
    for (uint32_t byte = sdk_text_byte(grid, sdk_ref_local, index); byte != sdk_byte_end; byte = sdk_text_byte(grid, sdk_ref_local, index)) {
        part += byte == ' ' ? 1 : 0;
        if (byte != ' ' && part < export_parts) {
            parts[part] = parts[part] * export_base + (byte - '0');
        }
        index++;
    }
    TableSpot spot = {parts[0], parts[1], parts[export_parts - 1]};
    return spot;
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

static void put_name(SdkNode node, uint32_t slot) {
    sdk_scratch_clear();
    uint32_t index = 0;
    for (uint32_t byte = sdk_text_byte(node, slot, index); byte != sdk_byte_end; byte = sdk_text_byte(node, slot, index)) {
        (void)sdk_scratch_put(byte);
        index++;
    }
    for (uint32_t i = 0; extension[i] != 0; i++) {
        (void)sdk_scratch_put((uint8_t)extension[i]);
    }
}

uint32_t table_export_csv(SdkNode node, uint32_t grid_text, uint32_t name_text) {
    SdkNode grid = sdk_node_named(node, sdk_argument(grid_text));
    if (grid == sdk_node_none || sdk_kind(grid) != table_data_grid || sdk_child_count(grid) == 0 || sdk_text_length(grid, sdk_ref_local) > 0) {
        return 0;
    }
    uint32_t named = sdk_text_length(node, sdk_argument(name_text)) > 0 ? name_text : grid_text;
    put_name(node, sdk_argument(named));
    if (sdk_save_begin(node, sdk_ref_scratch, sdk_mime_csv) == 0) {
        return 0;
    }
    TableSpot start = {0, 0, 0};
    pump(grid, start);
    return 1;
}
