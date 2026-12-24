#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "packages/shared/shared.h"
#include "packages/shared/tests/scene.h"

enum {
    text_most = 200,
    tone_words = shared_tone_count - 1
};

static const char *const words[] = {"quiet",  "accent", "success", "warning", "error", "none",    "question", "review", "waiting",
                                    "stuck", "failed", "done",    "info",    "account", "machine", "folder",   "item"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t place_of(const char *text, uint32_t first, uint32_t end) {
    for (uint32_t place = first; place < end; place++) {
        if (strcmp(words[place], text) == 0) {
            return place + 1 - first;
        }
    }
    return 0;
}

static void require(bool holds) {
    if (!holds) {
        __builtin_trap();
    }
}

static void judge(const char *text) {
    uint32_t tone = place_of(text, 0, tone_words);
    uint32_t place = place_of(text, tone_words, tone_words + shared_sign_count);
    uint32_t sign = place > 0 ? place - 1 : shared_sign_none;
    require(shared_tone(scene_node(), scene_probe_word) == tone);
    require(shared_sign(scene_node(), scene_probe_word) == sign);
    scene_rows("tone", &text, 1);
    require(shared_row_tone(scene_node(), scene_probe_rows, 0) == tone);
    scene_rows("sign", &text, 1);
    require(shared_row_sign(scene_node(), scene_probe_rows, 0) == sign);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    char text[text_most + 1] = {0};
    if (size > 0) {
        memcpy(text, data, size < text_most ? size : text_most);
    }
    scene_open(scene_probe(), 0);
    scene_bound(scene_probe_word, "/word");
    scene_bound(scene_probe_rows, "/rows");
    scene_data_text("/word", text);
    if (scene_node() != sdk_node_none) {
        judge(text);
    }
    return 0;
}
