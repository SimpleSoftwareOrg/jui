#ifndef JUI_CORE_DATA_SRC_PATH_H
#define JUI_CORE_DATA_SRC_PATH_H

#include "core/data/data.h"

bool path_next(JuiBytes path, uint32_t *offset, JuiBytes *segment);
bool path_is_key(JuiBytes segment, JuiBytes key);
bool path_index(JuiBytes segment, uint32_t *index);
bool path_index_below(JuiBytes segment, uint32_t *index, uint32_t limit);
bool path_forbidden(JuiBytes segment);
bool path_decode(JuiBytes segment, uint8_t *out, uint32_t capacity, uint32_t *length);

#endif
