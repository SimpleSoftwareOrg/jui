#include "context.h"

#include <string.h>

static const uint8_t no_bytes[] = "";

static JuiLocalText *local_for(uint32_t node) {
    JuiEngine *engine = context_engine();
    JuiLocalTexts *texts = &engine->local_texts;
    for (uint32_t i = 0; i < texts->count; i++) {
        if (texts->texts[i].row == engine->frame.row[node] && texts->texts[i].item == engine->frame.item[node]) {
            return &texts->texts[i];
        }
    }
    return 0;
}

JuiValue context_local_text(uint32_t node) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    const JuiLocalText *text = local_for(node);
    value.type = jui_type_string;
    value.text.bytes = text != 0 ? text->bytes : no_bytes;
    value.text.length = text != 0 ? text->length : 0;
    return value;
}

static void local_drop(JuiLocalText *text) {
    JuiLocalTexts *texts = &context_engine()->local_texts;
    texts->count--;
    JuiLocalText *last = &texts->texts[texts->count];
    if (last != text) {
        memcpy(text, last, sizeof *text);
    }
}

void context_local_yields(uint32_t node, bool yields) {
    JuiLocalText *kept = local_for(node);
    if (kept != 0) {
        kept->yields = yields;
    }
}

static JuiLocalText *local_add(uint32_t node) {
    JuiEngine *engine = context_engine();
    JuiLocalTexts *texts = &engine->local_texts;
    uint32_t place = 0;
    while (place < texts->count && (texts->count < jui_local_text_cap || !texts->texts[place].yields)) {
        place++;
    }
    if (place == jui_local_text_cap) {
        return 0;
    }
    JuiLocalText *text = &texts->texts[place];
    texts->count += place == texts->count ? 1 : 0;
    text->row = engine->frame.row[node];
    text->item = engine->frame.item[node];
    text->length = 0;
    text->yields = false;
    return text;
}

bool context_local_put(uint32_t node, JuiBytes text) {
    JuiLocalText *kept = local_for(node);
    if (text.length == 0 && kept != 0) {
        local_drop(kept);
    }
    if (text.length == 0) {
        return true;
    }
    kept = kept != 0 || text.length > jui_local_text_bytes ? kept : local_add(node);
    if (kept == 0 || text.length > jui_local_text_bytes) {
        return false;
    }
    memmove(kept->bytes, text.bytes, text.length);
    kept->length = text.length;
    return true;
}

void jui_frame_local_texts_forget(JuiEngine *engine, uint32_t surface) {
    JuiLocalTexts *texts = &engine->local_texts;
    uint32_t i = 0;
    while (i < texts->count) {
        if (jui_component_surface(&engine->tables, texts->texts[i].row) != surface) {
            i++;
            continue;
        }
        texts->count--;
        if (i < texts->count) {
            memcpy(&texts->texts[i], &texts->texts[texts->count], sizeof texts->texts[i]);
        }
    }
}
