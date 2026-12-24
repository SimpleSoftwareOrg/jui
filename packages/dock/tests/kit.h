#ifndef JUI_PACKAGES_DOCK_TESTS_KIT_H
#define JUI_PACKAGES_DOCK_TESTS_KIT_H

#include "packages/dock/src/layout.h"

bool kit_read(DockLayout *layout, const char *text, uint32_t length);
void kit_know_all(DockLayout *layout, uint32_t left_out);
void kit_know_letters(DockLayout *layout);
void kit_keys(DockLayout *layout, uint32_t known, uint32_t seed);
bool kit_inside(const DockLayout *layout);
bool kit_apart(const DockLayout *layout);
bool kit_least(const DockLayout *layout);
bool kit_in_group(const DockLayout *layout, const DockPanel *panel);

#endif
