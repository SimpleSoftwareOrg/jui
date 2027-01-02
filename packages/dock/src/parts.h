#ifndef JUI_PACKAGES_DOCK_SRC_PARTS_H
#define JUI_PACKAGES_DOCK_SRC_PARTS_H

#include "catalog.h"
#include "layout.h"
#include "packages/dock/dock.h"

enum {
    dock_height_default = 480,
    dock_thin_parts = 16,
    dock_answer_ms = 2000,
    dock_told_ms = 8000
};

typedef struct {
    uint32_t place;
    uint32_t current;
    uint32_t states;
} DockLook;

__attribute__((warn_unused_result)) SdkTextSpan dock_text_room(void);
__attribute__((warn_unused_result)) const DockLayout *dock_settled(SdkNode node);
__attribute__((warn_unused_result)) const DockLayout *dock_arranged(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) const DockLayout *dock_drawn(SdkNode node);
void dock_open(SdkNode node, uint32_t tab);
__attribute__((warn_unused_result)) uint32_t dock_title(uint32_t tab);
__attribute__((warn_unused_result)) uint32_t dock_part_of(SdkNode node, uint32_t place);
__attribute__((warn_unused_result)) uint32_t dock_place_of(SdkNode node, uint32_t part);
__attribute__((warn_unused_result)) uint32_t dock_known_tabs(SdkNode node);
__attribute__((warn_unused_result)) uint32_t dock_state(SdkNode node, const DockLayout *layout);
void dock_set_state(SdkNode node, const DockLayout *layout, uint32_t state);
void dock_forget_opened(SdkNode node, const DockLayout *layout);
void dock_forget_mark(SdkNode node, const DockLayout *layout);
__attribute__((warn_unused_result)) uint32_t dock_mark_of(SdkNode node, const DockLayout *layout);
void dock_put(const char *word, uint32_t number);
void dock_put_slot(SdkNode node, uint32_t slot);
__attribute__((warn_unused_result)) bool dock_tell(SdkNode node);
void dock_grab(SdkNode node, DockLayout *layout);
void dock_lose(SdkNode node, DockLayout *layout);
__attribute__((warn_unused_result)) uint32_t dock_take(SdkNode node, uint32_t place, SdkPoint point);
__attribute__((warn_unused_result)) uint32_t dock_pull(SdkNode node, SdkPoint point);
__attribute__((warn_unused_result)) uint32_t dock_drop(SdkNode node, bool inside);
__attribute__((warn_unused_result)) uint32_t dock_step(SdkNode node, uint32_t place, bool back);
__attribute__((warn_unused_result)) DockLook dock_look(SdkNode node, const DockLayout *layout);
void dock_strip(SdkNode node, const DockLayout *layout, uint32_t group, const DockLook *look);
void dock_paint_bars(SdkNode node, const DockLayout *layout, const DockLook *look);
__attribute__((warn_unused_result)) SdkSize dock_mark_measure(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) uint32_t dock_mark_event(SdkNode node, uint32_t kind, uint32_t argument);
void dock_mark_paint(SdkNode node, SdkPoint point, SdkSize size);
void dock_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize dock_measure(SdkNode node, SdkSize max);
void dock_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t dock_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif
