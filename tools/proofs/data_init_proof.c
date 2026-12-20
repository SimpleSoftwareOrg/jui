#include "core/data/data.h"

static JuiData data;

int main(void) {
    jui_data_init(&data);
    __CPROVER_assert(jui_data_open(&data, 0) == jui_data_ok, "a surface opens");
    return 0;
}
