#ifndef JUI_PACKAGES_DOCK_SRC_PARTS_H
#define JUI_PACKAGES_DOCK_SRC_PARTS_H

#include "catalog.h"
#include "layout.h"
#include "packages/dock/dock.h"

enum {
    dock_height_default = 480,
    dock_thin_parts = 16
};

typedef struct {
    uint32_t tab;
    uint32_t current;
    uint32_t states;
} DockLook;

SdkTextSpan dock_text_room(void);
const DockLayout *dock_settled(SdkNode node);
const DockLayout *dock_arranged(SdkNode node, SdkPoint point, SdkSize size);
void dock_open(SdkNode node, uint32_t tab);
uint32_t dock_title(uint32_t tab);
uint32_t dock_part_of(SdkNode node, uint32_t tab);
uint32_t dock_tab_of(SdkNode node, uint32_t part);
uint32_t dock_state(SdkNode node, const DockLayout *layout);
void dock_set_state(SdkNode node, const DockLayout *layout, uint32_t state);
uint32_t dock_known_tabs(SdkNode node);
void dock_forget_gone(SdkNode node, const DockLayout *layout);
uint32_t dock_mark_of(SdkNode node, const DockLayout *layout);
DockLook dock_look(SdkNode node, const DockLayout *layout);
void dock_strip(SdkNode node, const DockLayout *layout, uint32_t group, const DockLook *look);
void dock_constrain(SdkNode node, SdkSize max);
SdkSize dock_measure(SdkNode node, SdkSize max);
void dock_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t dock_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif
