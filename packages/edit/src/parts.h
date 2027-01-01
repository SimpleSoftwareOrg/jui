#ifndef JUI_PACKAGES_EDIT_SRC_PARTS_H
#define JUI_PACKAGES_EDIT_SRC_PARTS_H

#include <stdbool.h>

#include "catalog.h"
#include "packages/edit/edit.h"

enum {
    edit_halves = 2
};

__attribute__((warn_unused_result)) uint32_t edit_step(SdkNode node, bool forward);
void edit_button_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize edit_button_measure(SdkNode node, SdkSize max);
void edit_button_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t edit_button_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif
