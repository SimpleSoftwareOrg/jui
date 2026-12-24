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

uint32_t log_row_bytes(SdkNode node, uint32_t index) {
    return byte_length(node, sdk_log_line(node, index));
}

typedef struct {
    uint32_t used;
    uint32_t rows;
} LogScan;

static uint32_t trim_rows(SdkNode node, uint32_t first, uint32_t end, LogScan *scan) {
    uint32_t rows = scan->rows;
    uint32_t used = scan->used;
    while (rows > 0 && log_more_bytes(end - (first + rows)) > log_text_most - used) {
        rows--;
        used -= log_row_bytes(node, first + rows);
    }
    return rows;
}

LogFit log_rows_after(SdkNode node, uint32_t first, uint32_t end, uint32_t most) {
    LogScan scan = {0, 0};
    while (scan.rows < most && first + scan.rows < end) {
        uint32_t cost = log_row_bytes(node, first + scan.rows);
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

LogBack log_rows_before(SdkNode node, uint32_t low, uint32_t end, uint32_t most) {
    LogBack back = {0, 0};
    while (back.rows < most && low + back.rows < end) {
        uint32_t cost = log_row_bytes(node, end - back.rows - 1);
        if (cost > log_text_most - back.used) {
            break;
        }
        back.used += cost;
        back.rows++;
    }
    return back;
}
