#include "context.h"

#include <string.h>

static JuiSave *open_save(void) {
    JuiEngine *engine = context_engine();
    return engine != 0 && engine->calls.save.open ? &engine->calls.save : 0;
}

static void copy_text(uint8_t *into, JuiBytes text) {
    if (text.length > 0) {
        memcpy(into, text.bytes, text.length);
    }
}

static void ask(uint32_t request) {
    context_engine()->requests |= request;
}

uint32_t sdk_save_begin(SdkNode node, uint32_t slot, uint32_t mime) {
    JuiEngine *engine = context_engine();
    JuiSave *save = engine != 0 ? &engine->calls.save : 0;
    JuiBytes name = save != 0 && context_node(node) ? context_text(node, slot) : (JuiBytes){0, 0};
    if (save == 0 || save->open || save->flags != 0 || save->length != 0 || mime > sdk_mime_binary || name.length > jui_save_name_bytes) {
        return 0;
    }
    copy_text(save->name, name);
    save->name_length = name.length;
    save->mime = mime;
    save->flags = jui_save_begun;
    save->open = true;
    ask(jui_request_save);
    return 1;
}

uint32_t sdk_save_write(SdkNode node, uint32_t slot) {
    JuiSave *save = open_save();
    JuiBytes text = save != 0 && context_node(node) ? context_text(node, slot) : (JuiBytes){0, 0};
    if (save == 0 || text.length == 0 || text.length > jui_save_bytes - save->length) {
        return 0;
    }
    copy_text(save->bytes + save->length, text);
    save->length += text.length;
    ask(jui_request_save);
    return text.length;
}

void sdk_save_end(void) {
    JuiSave *save = open_save();
    if (save != 0) {
        save->open = false;
        save->flags |= jui_save_ended;
        ask(jui_request_save);
    }
}

void sdk_route_changed(SdkNode node, uint32_t slot, uint32_t how) {
    JuiEngine *engine = context_engine();
    JuiBytes text = engine != 0 && context_node(node) ? context_text(node, slot) : (JuiBytes){0, 0};
    if (engine == 0 || how > sdk_route_back || text.length > jui_route_bytes) {
        return;
    }
    JuiRouteState *route = &engine->calls.route;
    copy_text(route->text, text);
    route->length = text.length;
    route->how = how;
    route->row = engine->frame.row[node];
    ask(jui_request_route);
}

JuiSaveChunk jui_engine_save_take(JuiEngine *engine) {
    JuiSave *save = &engine->calls.save;
    JuiSaveChunk chunk = {save->flags, save->mime, {save->name, save->name_length}, {save->bytes, save->length}};
    save->flags = 0;
    save->length = 0;
    return chunk;
}

JuiRouteChange jui_engine_route_take(const JuiEngine *engine) {
    const JuiRouteState *route = &engine->calls.route;
    JuiRouteChange change = {route->how, {route->text, route->length}};
    return change;
}
