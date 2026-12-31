#include <inttypes.h>

#include "core/frame/names.h"
#include "core/frame/view.h"
#include "runner.h"

static uint32_t owner_of[jui_frame_node_cap];

static void map_owners(const JuiFrame *frame) {
    for (uint32_t i = 0; i < jui_frame_node_cap; i++) {
        owner_of[i] = RECORDS_NONE;
    }
    for (uint32_t i = frame->a11y_count; i > 0; i--) {
        uint32_t node = frame->a11y[i - 1].node;
        if (node < frame->nodes && node < jui_frame_node_cap) {
            owner_of[node] = i - 1;
        }
    }
}

static uint32_t owner_above(const JuiFrame *frame, uint32_t node) {
    for (uint32_t depth = 0; node < frame->nodes && node < jui_frame_node_cap && depth < jui_frame_level_cap; depth++) {
        if (owner_of[node] != RECORDS_NONE) {
            return owner_of[node];
        }
        node = frame->parent[node];
    }
    return RECORDS_NONE;
}

static uint32_t parent_entry(const JuiFrame *frame, uint32_t index) {
    uint32_t node = frame->a11y[index].node;
    if (node >= frame->nodes || node >= jui_frame_node_cap) {
        return RECORDS_NONE;
    }
    return owner_of[node] < index ? owner_of[node] : owner_above(frame, frame->parent[node]);
}

static JuiBytes description_text(const JuiFrame *frame, uint32_t node) {
    JuiBytes found = {0, 0};
    for (uint32_t i = 0; i < frame->description_count; i++) {
        if (frame->descriptions[i].node == node) {
            found = (JuiBytes){frame->text + frame->descriptions[i].offset, frame->descriptions[i].length};
        }
    }
    return found;
}

static bool hex_field(FILE *file, JuiBytes text, int after) {
    bool done = true;
    for (uint32_t i = 0; i < text.length && done; i++) {
        done = fprintf(file, "%02x", text.bytes[i]) > 0;
    }
    return done && (text.length > 0 || fputc('-', file) != EOF) && fputc(after, file) != EOF;
}

static bool dump_node(FILE *file, JuiEngine *engine, uint32_t index) {
    const JuiFrame *frame = &engine->frame;
    const JuiA11y *entry = &frame->a11y[index];
    uint32_t node = entry->node < frame->nodes ? entry->node : 0;
    JuiShift shift = jui_frame_content_shift(frame, node);
    int64_t left = (int64_t)sdk_left(frame->point[node]) - shift.across;
    int64_t top = (int64_t)sdk_top(frame->point[node]) - shift.down;
    uint32_t hidden = jui_frame_hidden(frame, node) ? 1 : 0;
    bool done = fprintf(file, "node %u %u %" PRId64 " %" PRId64 " %u %u %u ", index, parent_entry(frame, index), left, top,
                        sdk_width(frame->size[node]), sdk_height(frame->size[node]), hidden) > 0;
    JuiBytes name = jui_frame_name(engine, entry->node, entry->text_offset, entry->text_length);
    JuiBytes value = jui_frame_text(frame, entry->value_offset, entry->value_length);
    return done && hex_field(file, name, ' ') && hex_field(file, value, ' ') && hex_field(file, description_text(frame, node), '\n');
}

static bool dump_owners(FILE *file, const JuiFrame *frame) {
    bool done = fputs("owners", file) >= 0;
    for (uint32_t i = 0; i < frame->draw_count && done; i++) {
        done = fprintf(file, " %u", owner_above(frame, frame->draws[i].node)) > 0;
    }
    return done && fputc('\n', file) != EOF;
}

static bool dump_shifts(FILE *file, const JuiFrame *frame) {
    bool done = fputs("shifts", file) >= 0;
    for (uint32_t i = 0; i < frame->draw_count && done; i++) {
        uint32_t node = frame->draws[i].node;
        JuiShift shift = node < frame->nodes ? jui_frame_content_shift(frame, node) : (JuiShift){0, 0};
        done = fprintf(file, " %" PRId64 ",%" PRId64, (int64_t)shift.across, (int64_t)shift.down) > 0;
    }
    return done && fputc('\n', file) != EOF;
}

static bool dump_seen(FILE *file, const JuiFrame *frame) {
    bool done = fputs("seen", file) >= 0;
    for (uint32_t i = 0; i < frame->a11y_count && done; i++) {
        uint32_t node = frame->a11y[i].node < frame->nodes ? frame->a11y[i].node : 0;
        JuiView box;
        JuiRect visible = jui_frame_visible_box(frame, node);
        jui_view_of(&visible, jui_frame_outer_shift(frame, node), jui_shift_css, &box);
        JuiView clip = jui_frame_view(frame, node, frame->clip[node], jui_shift_css);
        jui_view_cut(&box, &clip, &box);
        done = fprintf(file, " %" PRId32 ",%" PRId32 ",%" PRId32 ",%" PRId32, box.across.start, box.down.start, box.across.end - box.across.start,
                       box.down.end - box.down.start) > 0;
    }
    return done && fputc('\n', file) != EOF;
}

bool runner_nodes(FILE *file, JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    map_owners(frame);
    bool done = true;
    for (uint32_t i = 0; i < frame->a11y_count && done; i++) {
        done = dump_node(file, engine, i);
    }
    return done && dump_owners(file, frame) && dump_shifts(file, frame) && dump_seen(file, frame);
}
