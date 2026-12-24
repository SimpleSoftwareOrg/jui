#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "kit.h"

enum {
    text_room = dock_text_most + 64,
    edit_bytes = 3,
    cut_most = 6
};

static const char opening[] = "row(600:tabs(a,b*),400:column(500:tabs(c),500:tabs(d)))";
static const char *const pieces[] = {"row(500:", "column(500:", "),500:", ",500:", "tabs(", ")", ",", "*", "a", "e", "1", "0", "_", ""};
static DockLayout layout;
static char text[text_room];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t edited(uint32_t length, const uint8_t *data) {
    const char *piece = pieces[data[1] % (sizeof pieces / sizeof pieces[0])];
    uint32_t place = data[0] % (length + 1);
    uint32_t added = (uint32_t)strlen(piece);
    uint32_t cut = data[2] % cut_most;
    cut = cut > length - place ? length - place : cut;
    if (length - cut + added > text_room) {
        return length;
    }
    memmove(text + place + added, text + place + cut, length - place - cut);
    memcpy(text + place, piece, added);
    return length - cut + added;
}

static void judge(uint32_t length, uint32_t seed) {
    SdkSize size = sdk_size(seed % 4096, seed / 4096 % 4096);
    if (!kit_read(&layout, text, length)) {
        dock_one_group(&layout, seed % (dock_known_most * 2));
    }
    kit_know_all(&layout, seed >> 8);
    dock_places(&layout, sdk_point(seed % 7, seed % 5), size);
    SdkSize least = layout.nodes[0].least;
    bool fits = sdk_width(size) >= sdk_width(least) && sdk_height(size) >= sdk_height(least);
    if (!kit_inside(&layout) || !kit_apart(&layout) || (fits && !kit_least(&layout))) {
        __builtin_trap();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t length = size < text_room ? (uint32_t)size : text_room;
    uint32_t seed = length;
    memcpy(text, data, length);
    judge(length, seed * 2654435761u);
    length = sizeof opening - 1;
    memcpy(text, opening, length);
    for (size_t place = 0; place + edit_bytes <= size; place += edit_bytes) {
        length = edited(length, data + place);
        seed = seed * 31 + data[place] * 65537u + data[place + 1] * 257u + data[place + 2];
        judge(length, seed);
    }
    return 0;
}
