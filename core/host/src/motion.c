#include "core/host/host.h"
#include "text/edit/edit.h"

static uint32_t moved(struct text_span span, uint32_t byte, JuiMotion motion) {
    switch (motion) {
    case jui_motion_cluster_next: return text_edit_next_cluster(span, byte);
    case jui_motion_cluster_previous: return text_edit_previous_cluster(span, byte);
    case jui_motion_word_next: return text_edit_next_word(span, byte);
    case jui_motion_word_previous: return text_edit_previous_word(span, byte);
    case jui_motion_word_start: return text_edit_word_at(span, byte).start;
    default: return text_edit_word_at(span, byte).end;
    }
}

uint32_t jui_host_text_move_raw(const uint8_t *bytes, uint32_t length, uint32_t index, JuiMotion motion) {
    JuiBytes text = {bytes, length};
    struct text_span span = {bytes, length};
    return jui_bytes_points_before(text, moved(span, jui_bytes_point_at(text, index), motion));
}
