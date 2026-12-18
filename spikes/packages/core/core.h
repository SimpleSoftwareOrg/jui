#ifndef JUI_PACKAGES_CORE_H
#define JUI_PACKAGES_CORE_H

#include "jui_sdk.h"

enum {
    core_node_cap = 1024,
    core_slot_cap = 4,
    core_slot_own = 255,
    core_package_basic = 0,
    core_package_chart = 1,
    core_level_cap = 4
};

enum {
    core_register_ok = 0,
    core_register_slot = 1,
    core_register_abi = 2,
    core_register_catalog = 3,
    core_register_bounds = 4,
    core_register_shape = 5
};

void core_scene(uint32_t rows, uint32_t charts, uint32_t bars);
uint32_t core_frame(void);
uint32_t core_frames(uint32_t count);
uint32_t core_digest(void);
uint32_t core_placeholders(void);
uint32_t core_package_calls(void);
uint32_t core_quad_count(void);

uint32_t core_node_count(void);
uint32_t core_node_slot(SdkNode node);
uint32_t core_node_type(SdkNode node);
uint32_t core_node_placed(SdkNode node);
SdkPoint core_node_point(SdkNode node);
SdkSize core_node_size(SdkNode node);
void core_node_set_size(SdkNode node, SdkSize size);
uint32_t core_catalog_hash(uint32_t slot);
uint32_t core_text(SdkNode node, uint32_t slot, const char **bytes);
void core_count_call(void);
uint32_t core_register(uint32_t slot, const SdkPackage *package);
uint32_t core_connect(uint32_t slot);

void sdk_reset_frame(void);
uint32_t sdk_digest(void);
uint32_t sdk_quads(void);

#endif
