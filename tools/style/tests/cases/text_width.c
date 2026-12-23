#include "core/sdk/sdk.h"

void paint_title(SdkNode node, SdkPoint point) {
    sdk_text_draw(node, 0, point, sdk_style_strong);
}
