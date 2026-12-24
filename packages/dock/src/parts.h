#ifndef JUI_PACKAGES_DOCK_SRC_PARTS_H
#define JUI_PACKAGES_DOCK_SRC_PARTS_H

#include "catalog.h"
#include "layout.h"
#include "packages/dock/dock.h"

enum {
    dock_height_default = 480,
    dock_halves = 2,
    dock_thin_parts = 16,
    dock_inset_parts = 8
};

const DockLayout *dock_arranged(SdkNode node, SdkPoint point, SdkSize size);
void dock_strip(SdkNode node, const DockLayout *layout, uint32_t group);
void dock_constrain(SdkNode node, SdkSize max);
SdkSize dock_measure(SdkNode node, SdkSize max);
void dock_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif
