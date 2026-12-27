#include "core/components/basic/basic.h"
#include "core/host/host.h"
#include "pass.h"
#include "records/records.h"

static bool is_basic(const Pass *pass, uint32_t node, uint32_t kind) {
    const JuiTables *tables = &pass->engine->tables;
    uint32_t row = pass->frame->row[node];
    return jui_component_catalog(tables, row) == jui_catalog_basic && jui_component_kind(tables, row) == kind;
}

static bool to_the_edge(const JuiFrame *frame, uint32_t node) {
    for (uint32_t outer = node; outer < frame->nodes; outer = frame->parent[outer]) {
        if ((frame->again[outer] & jui_round_edge) != 0) {
            return true;
        }
    }
    return false;
}

static JuiRect cut_by(const JuiFrame *frame, JuiRect shown, uint32_t clip) {
    uint32_t index = clip & ~(uint32_t)jui_clip_layer;
    return index == 0 || index > frame->clip_count ? shown : pass_common(shown, frame->clips[index - 1]);
}

static bool without_border(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->node == node && draw->kind == jui_draw_rect && pass_box(draw) == sdk_box_button_borderless) {
            return true;
        }
    }
    return false;
}

static JuiRect judged_part(const Pass *pass, uint32_t node) {
    const JuiFrame *frame = pass->frame;
    JuiRect rect = pass_node_rect(frame, node);
    uint32_t reach = jui_host_token(sdk_token_control_padding);
    bool row = (frame->rows[node] & jui_row_answers) != 0 && without_border(frame, node);
    if (!row || sdk_width(rect.size) < reach + reach) {
        return rect;
    }
    return (JuiRect){rect.point + sdk_point(reach, 0), rect.size - sdk_size(reach + reach, 0)};
}

static void judge(const Pass *pass, uint32_t node, JuiRect rect, uint32_t clip) {
    JuiRect shown = cut_by(pass->frame, pass_shown(pass->frame, node, rect), clip);
    if (sdk_width(shown.size) == 0 || sdk_height(shown.size) == 0 || to_the_edge(pass->frame, node)) {
        return;
    }
    uint32_t space = jui_host_token(sdk_token_card_padding);
    uint32_t window = sdk_width(pass_viewport(pass->engine).size);
    uint32_t left = sdk_left(shown.point);
    uint32_t right = left + sdk_width(shown.size);
    uint32_t short_left = left < space ? space - left : 0;
    uint32_t short_right = right + space > window ? right + space - window : 0;
    uint32_t missing = short_left > short_right ? short_left : short_right;
    if (missing > 0) {
        pass_found(pass, "page_space", node, missing);
    }
}

static bool is_content(const JuiDraw *draw) {
    return draw->kind == jui_draw_text || draw->kind == jui_draw_icon || draw->kind == jui_draw_image;
}

static bool is_part(const Pass *pass, uint32_t node) {
    bool card = node != 0 && is_basic(pass, node, jui_basic_card);
    return card || (pass_target(pass->frame, node) && node != 0 && !is_basic(pass, node, jui_basic_column));
}

void rule_page_space(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    if ((pass->engine->viewport_record.device & records_device_window) == 0) {
        return;
    }
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        uint32_t node = frame->draws[i].node;
        if (node < frame->nodes && is_content(&frame->draws[i]) && !is_basic(pass, node, jui_basic_tabs)) {
            judge(pass, node, (JuiRect){frame->draws[i].point, frame->draws[i].size}, frame->draws[i].clip);
        }
    }
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (!jui_frame_hidden(frame, node) && is_part(pass, node) && !is_basic(pass, node, jui_basic_tabs)) {
            judge(pass, node, judged_part(pass, node), frame->clip[node]);
        }
    }
}
