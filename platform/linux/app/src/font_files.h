#ifndef JUI_PLATFORM_LINUX_APP_FONT_FILES_H
#define JUI_PLATFORM_LINUX_APP_FONT_FILES_H

#include <stdbool.h>
#include <stdint.h>

enum app_font_limits { app_font_chunks = 13, app_font_mono_files = 2, app_font_files = app_font_chunks + app_font_mono_files };

const char *app_font_prefix(uint32_t file);
uint32_t app_font_core_file(uint32_t file);
bool app_font_wanted(uint32_t file, uint32_t theme);

#endif
