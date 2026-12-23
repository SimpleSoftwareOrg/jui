#include "parts.h"

static uint32_t byte_length(SdkNode node, uint32_t slot) {
    uint32_t low = 0;
    uint32_t high = 1;
    while (sdk_text_byte(node, slot, high - 1) != sdk_byte_end) {
        low = high;
        high *= log_twice;
    }
    while (low + 1 < high) {
        uint32_t middle = low + (high - low) / log_twice;
        if (sdk_text_byte(node, slot, middle - 1) != sdk_byte_end) {
            low = middle;
        } else {
            high = middle;
        }
    }
    return low;
}

static uint32_t glyphs_across(SdkNode node) {
    sdk_scratch_clear();
    (void)sdk_scratch_put('0');
    uint32_t glyph = sdk_width(sdk_text_size(node, sdk_ref_scratch, log_font_style(node) | sdk_text_one_line, 0));
    return glyph > 0 ? log_text_width(sdk_child_size(node)) / glyph : 0;
}

static uint32_t text_cost(SdkNode node, uint32_t index, uint32_t across) {
    uint32_t slot = sdk_log_line(node, index);
    uint32_t bytes = byte_length(node, slot);
    return sdk_text_length(node, slot) > across ? log_twice * bytes + log_ellipsis_bytes : bytes;
}

typedef struct {
    uint32_t across;
    uint32_t used;
    uint32_t rows;
} LogScan;

static uint32_t trim_rows(SdkNode node, uint32_t first, uint32_t end, LogScan *scan) {
    uint32_t rows = scan->rows;
    uint32_t used = scan->used;
    while (rows > 0 && log_more_bytes(end - (first + rows)) > log_text_most - used) {
        rows--;
        used -= text_cost(node, first + rows, scan->across);
    }
    return rows;
}

LogFit log_rows_after(SdkNode node, uint32_t first, uint32_t end, uint32_t most) {
    LogScan scan = {.across = glyphs_across(node)};
    while (scan.rows < most && first + scan.rows < end) {
        uint32_t cost = text_cost(node, first + scan.rows, scan.across);
        if (cost > log_text_most - scan.used) {
            break;
        }
        scan.used += cost;
        scan.rows++;
    }
    bool more = scan.rows < most && first + scan.rows < end;
    uint32_t rows = more ? trim_rows(node, first, end, &scan) : scan.rows;
    return (LogFit){rows, more};
}

uint32_t log_row_bytes(SdkNode node, uint32_t index) {
    return text_cost(node, index, glyphs_across(node));
}

LogBack log_rows_before(SdkNode node, uint32_t low, uint32_t end, uint32_t most) {
    uint32_t across = glyphs_across(node);
    LogBack back = {0, 0};
    while (back.rows < most && low + back.rows < end) {
        uint32_t cost = text_cost(node, end - back.rows - 1, across);
        if (cost > log_text_most - back.used) {
            break;
        }
        back.used += cost;
        back.rows++;
    }
    return back;
}
