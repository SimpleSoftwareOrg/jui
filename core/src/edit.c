#include <string.h>

#include "core/core.h"
#include "core/src/internal.h"
#include "platform/web/host/host.h"

typedef enum {
    word_text,
    word_length,
    word_selection_start,
    word_selection_end,
    word_compose_start,
    word_compose_end,
    word_left,
    word_top,
    word_width,
    word_height,
    word_flags
} EditWord;

static uint32_t words[jui_core_edit_words];
static uint32_t shown[jui_core_edit_words];
static bool published;

static uint32_t device(const JuiEngine *engine, uint32_t pixels) {
    uint64_t scaled = (uint64_t)pixels * engine->scale / jui_scale_unit;
    return core_low_word(scaled);
}

static void fill(const JuiEngine *engine, const JuiEditState *state) {
    words[word_text] = core_address(state->text.bytes);
    words[word_length] = state->text.length;
    words[word_selection_start] = state->selection_start;
    words[word_selection_end] = state->selection_end;
    words[word_compose_start] = state->compose_start;
    words[word_compose_end] = state->compose_end;
    words[word_left] = device(engine, sdk_left(state->caret.point));
    words[word_top] = device(engine, sdk_top(state->caret.point));
    words[word_width] = device(engine, sdk_width(state->caret.size));
    words[word_height] = device(engine, sdk_height(state->caret.size));
    words[word_flags] = state->flags;
}

static int32_t signed_of(uint32_t value) {
    return value < INT32_MAX ? (int32_t)value : INT32_MAX;
}

bool core_publish_edit(JuiEngine *engine) {
    JuiEditState state;
    uint32_t requests = jui_engine_take_requests(engine);
    bool asked = requests == 0 || host_clipboard(requests, engine->clip, engine->clip_length);
    bool focused = jui_frame_edit_state(engine, &state);
    fill(engine, &state);
    words[word_text] = focused ? words[word_text] : 0;
    if (published && memcmp(words, shown, sizeof words) == 0) {
        return asked;
    }
    memcpy(shown, words, sizeof words);
    published = true;
    JuiBytes selected = jui_frame_selection(engine);
    const char *text = 0;
    memcpy(&text, &selected.bytes, sizeof text);
    bool placed = host_ime_area(signed_of(words[word_left]), signed_of(words[word_top]), signed_of(words[word_width]), signed_of(words[word_height]));
    return host_selection(text, selected.length) && placed && asked;
}

void core_edit_reset(void) {
    published = false;
}

uint32_t jui_web_edit_state(void) {
    return core_address(words);
}
