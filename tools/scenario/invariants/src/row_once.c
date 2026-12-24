#include "pass.h"

static bool repeats(const JuiA11yRows *rows, uint32_t index) {
    const JuiA11yRow *entry = &rows->rows[index];
    for (uint32_t i = 0; i < index; i++) {
        const JuiA11yRow *earlier = &rows->rows[i];
        if (earlier->node == entry->node && earlier->row == entry->row && earlier->column == entry->column) {
            return true;
        }
    }
    return false;
}

void rule_row_once(const Pass *pass) {
    const JuiA11yRows *rows = &pass->frame->a11y_rows;
    for (uint32_t i = 0; i < rows->count; i++) {
        if (repeats(rows, i)) {
            pass_found(pass, "row_once", rows->rows[i].node, rows->rows[i].row);
        }
    }
}
