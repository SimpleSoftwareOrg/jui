#include "core/frame/refuse.h"

#include "core/frame/scroll.h"

void jui_frame_refuse(JuiFrame *frame, JuiLimit limit, uint32_t cap, uint32_t node) {
    frame->refused += limit != jui_limit_rows ? 1 : 0;
    bool known = node < frame->nodes;
    if (known && jui_frame_unseen(frame, node, (JuiRect){frame->point[node], frame->size[node]})) {
        return;
    }
    if ((frame->losses >> limit & 1u) == 0) {
        frame->losses |= 1u << limit;
        frame->loss[limit] = (JuiLoss){known ? frame->row[node] : jui_row_none, cap};
    }
}

SdkSize jui_frame_window(const JuiEngine *engine) {
    return sdk_size(sdk_width(engine->viewport), sdk_height(engine->viewport) + engine->notice_height);
}
