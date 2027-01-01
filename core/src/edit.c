#include <string.h>

#include "core/core.h"
#include "core/host/host.h"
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
    word_flags,
    word_letters,
    word_across,
    word_down,
    word_size,
    known_words
} EditWord;

static uint32_t words[known_words];
static uint32_t shown[known_words];
static bool published;

static uint32_t device(const JuiEngine *engine, uint32_t pixels) {
    uint64_t scaled = (uint64_t)pixels * engine->scale / jui_scale_unit;
    return jui_low_half(scaled);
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
    words[word_flags] = state->flags | (engine->focus.muted ? (uint32_t)sdk_editor_disabled : 0);
    words[word_letters] = jui_bytes_hash(state->text);
    words[word_across] = sdk_left(state->caret_inside);
    words[word_down] = sdk_top(state->caret_inside);
    words[word_size] = jui_host_token(sdk_token_font_size_body);
}

static int32_t signed_of(uint32_t value) {
    return value < INT32_MAX ? (int32_t)value : INT32_MAX;
}

static bool publish_calls(JuiEngine *engine, uint32_t requests) {
    JuiSaveChunk chunk = (requests & jui_request_save) != 0 ? jui_engine_save_take(engine) : (JuiSaveChunk){0};
    bool begun = (chunk.flags & jui_save_begun) == 0 || host_save_begin(chunk.mime, chunk.name.bytes, chunk.name.length);
    bool saved = (requests & jui_request_save) == 0 || host_save((chunk.flags & jui_save_ended) != 0, chunk.bytes.bytes, chunk.bytes.length);
    JuiRouteChange change = jui_engine_route_take(engine);
    bool routed = (requests & jui_request_route) == 0 || host_route(change.how, change.text.bytes, change.text.length);
    return begun && saved && routed;
}

bool core_publish_edit(JuiEngine *engine) {
    JuiEditState state;
    uint32_t requests = jui_engine_take_requests(engine);
    uint32_t clipboard = requests & ~(uint32_t)(jui_request_save | jui_request_route);
    bool asked = (clipboard == 0 || host_clipboard(clipboard, engine->clip, engine->clip_length)) && publish_calls(engine, requests);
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
