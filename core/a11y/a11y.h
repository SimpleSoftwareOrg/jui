#ifndef JUI_CORE_A11Y_A11Y_H
#define JUI_CORE_A11Y_A11Y_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/frame.h"

enum {
    jui_a11y_update_bytes = 4096,
    jui_a11y_node_words = 12,
    jui_a11y_none = 0x7fffffff,
    jui_a11y_entry_cap = jui_a11y_cap + jui_a11y_row_cap
};

typedef struct {
    uint32_t entry_of[jui_frame_node_cap];
    uint32_t parent_of[jui_a11y_cap];
    uint32_t order_next[jui_a11y_cap + 1];
    uint32_t ids[jui_a11y_entry_cap];
    uint32_t hashes[jui_a11y_entry_cap];
    uint32_t known;
    uint32_t next_ids[jui_a11y_entry_cap];
    uint32_t next_hashes[jui_a11y_entry_cap];
    uint32_t next_known;
    uint8_t seen[jui_a11y_entry_cap];
    _Alignas(8) uint8_t bytes[jui_a11y_update_bytes];
    uint32_t length;
    bool pending;
} JuiA11yMirror;

void jui_a11y_reset(JuiA11yMirror *mirror);
uint32_t jui_a11y_update(JuiA11yMirror *mirror, const JuiEngine *engine);
uint32_t jui_a11y_identity(const JuiFrame *frame, uint32_t node);

#endif
