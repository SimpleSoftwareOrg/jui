#include "layout.h"

uint32_t dock_along(SdkSize size, bool row) {
    return row ? sdk_width(size) : sdk_height(size);
}

SdkSize dock_sized(uint32_t main, uint32_t cross, bool row) {
    return row ? sdk_size(main, cross) : sdk_size(cross, main);
}

uint32_t dock_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t dock_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}
