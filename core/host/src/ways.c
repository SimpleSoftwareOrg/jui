#include "core/host/ways.h"

#include "core/host/host.h"
#include "core/sdk/sdk.h"
#include "theme/theme_axes.h"

static const uint8_t ways[JUI_THEME_ID_COUNT][jui_way_count][jui_way_steps] = {
    [JUI_THEME_ID_ANT] = {[jui_way_colour] = {1, 3, 10, 22, 42, 75, 126, 180, 215, 236, 248, 254},
        [jui_way_opens] = {1, 137, 188, 214, 229, 238, 245, 249, 252, 254, 255},
        [jui_way_covers] = {1, 107, 159, 188, 207, 219, 229, 235, 241, 245, 248, 250, 252, 253, 254, 255},
        [jui_way_moves] = {1, 2, 5, 10, 17, 27, 42, 62, 90, 126, 164, 194, 215, 230, 241, 248, 252, 255}},
    [JUI_THEME_ID_MATERIAL] = {[jui_way_colour] = {1, 83, 156, 206, 233, 246, 252, 255},
        [jui_way_opens] = {1, 83, 156, 206, 233, 246, 252, 255},
        [jui_way_covers] = {1, 50, 101, 148, 186, 213, 230, 241, 248, 252, 254},
        [jui_way_moves] = {1, 48, 96, 142, 180, 208, 226, 237, 244, 249, 252, 254, 255}}};

uint32_t jui_host_way(uint32_t kind, uint32_t step) {
    bool moves = kind < jui_way_count && step < jui_way_steps && jui_host_token(sdk_token_motion_duration) != 0;
    uint32_t share = moves ? ways[jui_host_theme_id()][kind][step] : 0;
    return share != 0 ? share : jui_way_end;
}
