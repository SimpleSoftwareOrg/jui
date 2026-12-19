#ifndef JUI_PLATFORM_NATIVE_REPLAY_SRC_INTERNAL_H
#define JUI_PLATFORM_NATIVE_REPLAY_SRC_INTERNAL_H

#include "platform/native/replay/replay.h"

bool session_produce(const PackagesList *list, JuiBytes session);
JuiBytes session_records(void);

#endif
