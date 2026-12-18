#include "parts.h"

#include "core/components/basic/basic.h"

static uint32_t kind_of(const JuiEngine *engine, uint32_t node) {
    if (node >= engine->frame.nodes || jui_basic_package.abi_hash != sdk_abi_hash) {
        return jui_basic_kind_count;
    }
    uint32_t row = engine->frame.row[node];
    uint32_t kind = jui_component_kind(&engine->tables, row);
    bool basic = jui_component_catalog(&engine->tables, row) == jui_catalog_basic;
    return basic && kind < jui_basic_kind_count ? kind : jui_basic_kind_count;
}

void parts_constrain(const JuiEngine *engine, uint32_t node, SdkSize max) {
    uint32_t kind = kind_of(engine, node);
    if (kind < jui_basic_kind_count && jui_basic_components[kind].constrain != 0) {
        jui_basic_components[kind].constrain(node, max);
    }
}

SdkSize parts_measure(const JuiEngine *engine, uint32_t node, SdkSize max) {
    uint32_t kind = kind_of(engine, node);
    if (kind < jui_basic_kind_count && jui_basic_components[kind].measure != 0) {
        return jui_basic_components[kind].measure(node, max);
    }
    return sdk_size(jui_placeholder_width, sdk_token(sdk_token_control_height));
}

bool parts_paint(const JuiEngine *engine, uint32_t node, SdkPoint point, SdkSize size) {
    uint32_t kind = kind_of(engine, node);
    if (kind < jui_basic_kind_count && jui_basic_components[kind].paint != 0) {
        jui_basic_components[kind].paint(node, point, size);
        return true;
    }
    return false;
}

uint32_t parts_event(const JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument) {
    uint32_t component = kind_of(engine, node);
    if (component < jui_basic_kind_count && jui_basic_components[component].event != 0) {
        return jui_basic_components[component].event(node, kind, argument);
    }
    return 0;
}

uint32_t parts_min(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}
