#ifndef JUI_PLATFORM_NATIVE_APPS_APPS_H
#define JUI_PLATFORM_NATIVE_APPS_APPS_H

#include "core/components/basic/basic.h"
#include "platform/native/packages/packages.h"

enum apps_types { apps_nav_types = 7 };

extern const char *const apps_basic_names[jui_basic_kind_count];
extern const char *const apps_nav_names[apps_nav_types];
extern const char apps_nav_id[];

#endif
