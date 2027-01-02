#include "parts.h"

SdkPoint basic_place_next(BasicPlace *place, uint32_t span) {
    bool wrap = !place->chips ? place->placed : place->left > 0 && place->left + span > place->width;
    place->top += wrap ? place->row : 0;
    place->left = wrap ? 0 : place->left;
    SdkPoint corner = sdk_point(place->left, place->top);
    place->left += span + place->gap;
    place->placed = true;
    return corner;
}

void basic_put_text(const char *text) {
    for (uint32_t i = 0; text[i] != '\0'; i++) {
        (void)sdk_scratch_put((uint8_t)text[i]);
    }
}
