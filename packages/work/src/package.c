#include "badge.h"
#include "catalog.h"
#include "move_list.h"
#include "pace_bar.h"
#include "palette.h"
#include "sparkline.h"
#include "split_bar.h"
#include "state_row.h"
#include "tree_list.h"
#include "packages/work/work.h"

static const SdkComponent work_components[work_kind_count] = {
    [work_state_row] = {work_state_row_constrain, work_state_row_measure, work_state_row_paint, work_state_row_event, work_state_row_writes},
    [work_badge] = {work_badge_constrain, work_badge_measure, work_badge_paint, work_badge_event, work_badge_writes},
    [work_pace_bar] = {work_pace_bar_constrain, work_pace_bar_measure, work_pace_bar_paint, work_pace_bar_event, work_pace_bar_writes},
    [work_sparkline] = {work_sparkline_constrain, work_sparkline_measure, work_sparkline_paint, work_sparkline_event, work_sparkline_writes},
    [work_tree_list] = {work_tree_list_constrain, work_tree_list_measure, work_tree_list_paint, work_tree_list_event, work_tree_list_writes},
    [work_palette] = {work_palette_constrain, work_palette_measure, work_palette_paint, work_palette_event, work_palette_writes},
    [work_move_list] = {work_move_list_constrain, work_move_list_measure, work_move_list_paint, work_move_list_event, work_move_list_writes},
    [work_split_bar] = {work_split_bar_constrain, work_split_bar_measure, work_split_bar_paint, work_split_bar_event, work_split_bar_writes},
    [work_split_part] = {work_split_part_constrain, work_split_part_measure, work_split_part_paint, work_split_part_event, work_split_part_writes},
};

const SdkPackage work_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = work_catalog_hash, .component_count = work_kind_count, .components = work_components};

const SdkPackage *work_package(void) {
    return &work_descriptor;
}
