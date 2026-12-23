#include "pass.h"

enum {
    settled_layouts = 2,
    most_layouts = 4,
    jumps_with_focus = 2
};

void rule_layouts(const Pass *pass) {
    Invariants *checks = pass->checks;
    uint32_t layouts = pass->engine->builds - checks->builds;
    bool jumped = checks->counting && layouts > settled_layouts;
    uint32_t most_jumps = checks->focus_moved ? jumps_with_focus : 1;
    checks->jumps = jumped ? checks->jumps + 1 : 0;
    if (jumped && (layouts > most_layouts || checks->jumps > most_jumps)) {
        pass_found(pass, "layouts_per_frame", jui_row_none, layouts);
    }
}
