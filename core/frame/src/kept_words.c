#include "context.h"
#include "core/frame/refuse.h"

#include <string.h>

static JuiKept *place_of(JuiEngine *engine, uint32_t node, bool wanted) {
    uint32_t row = engine->frame.row[node];
    uint32_t item = engine->frame.item[node];
    JuiKept *place = 0;
    for (JuiKept *kept = engine->tables.kept; kept < engine->tables.kept + jui_kept_cap; kept++) {
        if (kept->owner == row && kept->item == item) {
            return kept;
        }
        if (wanted && (kept->owner == jui_row_none || (place == 0 && jui_frame_find(&engine->frame, kept->owner, kept->item) == jui_row_none))) {
            place = kept;
        }
    }
    if (place != 0) {
        memset(place->words, 0, sizeof place->words);
        place->owner = row;
        place->item = item;
    }
    return place;
}

static uint32_t *word_of(SdkNode node, uint32_t index, bool wanted) {
    if (!context_node(node) || index >= jui_kept_words) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    JuiKept *kept = place_of(engine, node, wanted);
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
