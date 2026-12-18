#ifndef JUI_CORE_SKIN_SKIN_H
#define JUI_CORE_SKIN_SKIN_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/frame.h"
#include "render/render.h"

bool jui_skin_paint(const JuiEngine *engine, struct render_list *list);

#endif
