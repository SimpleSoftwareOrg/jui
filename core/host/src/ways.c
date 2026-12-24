#include "core/host/ways.h"

#include "core/host/host.h"
#include "core/sdk/sdk.h"
#include "theme/theme_ways.h"

uint32_t jui_host_way(uint32_t kind, uint32_t step) {
    bool moves = kind < JUI_THEME_WAY_COUNT && step < JUI_THEME_WAY_STEPS && jui_host_token(sdk_token_motion_duration) != 0;
    uint32_t share = moves ? jui_theme_ways[jui_host_theme_id()][kind][step] : 0;
    return share != 0 ? share : jui_way_end;
}
