#include "pass.h"

void rule_refused(const Pass *pass) {
    if (pass->frame->refused > 0) {
        pass_found(pass, "nothing_refused", jui_row_none, pass->frame->refused);
    }
}
