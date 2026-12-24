#include <string.h>

#include "pass.h"

enum {
    form_item_kind = 7,
    label_share = 4
};

static const char form_catalog_name[] = "io.github.simplesoftwareorg.jui.form.v1";

static bool is_form_catalog(const JuiEngine *engine, uint32_t catalog) {
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        if (engine->catalog_of[slot] == catalog && engine->catalog_name_length[slot] == sizeof form_catalog_name - 1) {
            return memcmp(engine->catalog_name[slot], form_catalog_name, sizeof form_catalog_name - 1) == 0;
        }
    }
    return false;
}

static bool is_form_item(const Pass *pass, uint32_t node) {
    const JuiTables *tables = &pass->engine->tables;
    uint32_t row = pass->frame->row[node];
    uint32_t catalog = jui_component_catalog(tables, row);
    return catalog != jui_catalog_basic && jui_component_kind(tables, row) == form_item_kind && is_form_catalog(pass->engine, catalog);
}

void rule_form_label(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (jui_frame_hidden(frame, node) || frame->count[node] == 0 || !is_form_item(pass, node)) {
            continue;
        }
        JuiRect item = pass_node_rect(frame, node);
        JuiRect field = pass_node_rect(frame, frame->first[node]);
        uint32_t label = sdk_left(field.point) - sdk_left(item.point);
        if (label * label_share > sdk_width(item.size)) {
            pass_found(pass, "form_label", node, label);
        }
    }
}
