#include "core/components/basic/basic.h"
#include "core/host/host.h"
#include "pass.h"

enum {
    centre_slack = 2,
    both = 2
};

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t right;
    uint32_t bottom;
} Span;

static bool is_button(const Pass *pass, uint32_t node) {
    const JuiTables *tables = &pass->engine->tables;
    uint32_t row = pass->frame->row[node];
    return jui_component_catalog(tables, row) == jui_catalog_basic && jui_component_kind(tables, row) == jui_basic_button;
}

static bool busy(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node && (frame->a11y[i].flags & sdk_a11y_busy) != 0) {
            return true;
        }
    }
    return false;
}

static uint32_t apart(uint32_t one, uint32_t other) {
    return one > other ? one - other : other - one;
}

static uint32_t off_centre(JuiRect outer, const Span *drawn) {
    uint32_t across = apart(both * sdk_left(outer.point) + sdk_width(outer.size), drawn->left + drawn->right) / both;
    uint32_t down = apart(both * sdk_top(outer.point) + sdk_height(outer.size), drawn->top + drawn->bottom) / both;
    return across > down ? across : down;
}

static void widen(Span *drawn, const JuiDraw *draw) {
    uint32_t right = sdk_left(draw->point) + sdk_width(draw->size);
    uint32_t bottom = sdk_top(draw->point) + sdk_height(draw->size);
    drawn->left = sdk_left(draw->point) < drawn->left ? sdk_left(draw->point) : drawn->left;
    drawn->top = sdk_top(draw->point) < drawn->top ? sdk_top(draw->point) : drawn->top;
    drawn->right = right > drawn->right ? right : drawn->right;
    drawn->bottom = bottom > drawn->bottom ? bottom : drawn->bottom;
}

static bool content_of(const JuiFrame *frame, uint32_t node, Span *drawn) {
    *drawn = (Span){UINT32_MAX, UINT32_MAX, 0, 0};
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        if (frame->draws[i].node != node && pass_encloses(frame, node, frame->draws[i].node)) {
            widen(drawn, &frame->draws[i]);
        }
    }
    return drawn->right > drawn->left;
}

static uint32_t allowed(const JuiFrame *frame, uint32_t node) {
    uint32_t taken = both * jui_host_token(sdk_token_control_padding);
    bool full = frame->count[node] > 0 && sdk_width(frame->size[frame->first[node]]) + taken >= sdk_width(frame->size[node]);
    return full ? jui_host_token(sdk_token_font_size_body) : centre_slack;
}

void rule_centred(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        Span drawn;
        if (jui_frame_hidden(frame, node) || !is_button(pass, node) || busy(frame, node) || !content_of(frame, node, &drawn)) {
            continue;
        }
        uint32_t off = off_centre(pass_node_rect(frame, node), &drawn);
        if (off > allowed(frame, node)) {
            pass_found(pass, "button_label_centred", node, off);
        }
    }
}
