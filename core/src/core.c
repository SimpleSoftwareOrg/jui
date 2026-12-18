#include "core/core.h"

uint32_t jui_core_share_of_extent(uint32_t extent, uint32_t share_count, uint32_t share_index) {
    if (share_count == 0 || share_index >= share_count) {
        return 0;
    }
    uint32_t base_share = extent / share_count;
    uint32_t remainder = extent % share_count;
    return share_index < remainder ? base_share + 1 : base_share;
}
