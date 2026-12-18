#ifndef JUI_CORE_SKIN_SRC_SKIN_H
#define JUI_CORE_SKIN_SRC_SKIN_H

#include "core/skin/skin.h"

typedef struct {
    uint32_t fill;
    uint32_t border;
    uint32_t width;
    uint32_t radius;
} BoxTokens;

enum {
    token_none = sdk_token_count
};

BoxTokens skin_box_tokens(uint32_t box, uint32_t variants);
struct render_colour skin_colour(uint32_t token);
int32_t skin_metric(uint32_t token);
int32_t skin_pixels(uint32_t value);
int32_t skin_device(uint32_t value);
void skin_set_scale(uint32_t scale);
struct render_area skin_area(SdkPoint point, SdkSize size);
uint32_t skin_text_colour(uint32_t style);
bool skin_text(const JuiEngine *engine, const JuiDraw *draw, struct render_list *list, bool inverse);

#endif
