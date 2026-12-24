#include "context.h"
#include "core/frame/refuse.h"

#include <string.h>

static bool on_page(const JuiFrame *frame, uint32_t row) {
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (frame->row[node] == row) {
            return true;
        }
    }
    return false;
}

static JuiKept *place_of(JuiEngine *engine, uint32_t row, bool wanted) {
    JuiKept *place = 0;
    for (JuiKept *kept = engine->tables.kept; kept < engine->tables.kept + jui_kept_cap; kept++) {
        if (kept->owner == row) {
            return kept;
        }
        if (wanted && (kept->owner == jui_row_none || (place == 0 && !on_page(&engine->frame, kept->owner)))) {
            place = kept;
        }
    }
    if (place != 0) {
        memset(place->words, 0, sizeof place->words);
        place->owner = row;
    }
    return place;
}

static uint32_t *word_of(SdkNode node, uint32_t index, bool wanted) {
    if (!context_node(node) || index >= jui_kept_words) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    JuiKept *kept = place_of(engine, engine->frame.row[node], wanted);
    if (kept == 0 && wanted) {
        jui_frame_refuse(&engine->frame, jui_limit_kept, jui_kept_cap, node);
    }
    return kept != 0 ? &kept->words[index] : 0;
}

uint32_t sdk_word(SdkNode node, uint32_t index) {
    const uint32_t *word = word_of(node, index, false);
    return word != 0 ? *word : 0;
}

uint32_t sdk_set_word(SdkNode node, uint32_t index, uint32_t value) {
    uint32_t *word = word_of(node, index, true);
    if (word != 0) {
        *word = value;
    }
    return word != 0;
}
