#ifndef JUI_PACKAGES_SHARED_TESTS_SCENE_H
#define JUI_PACKAGES_SHARED_TESTS_SCENE_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"
#include "core/sdk/sdk.h"

enum {
    scene_held_cap = 4
};

enum {
    scene_probe_word = 0,
    scene_probe_rows = 1,
    scene_probe_label = 2
};

__attribute__((warn_unused_result)) const SdkPackage *scene_probe(void);
__attribute__((warn_unused_result)) JuiPackageStatus scene_register(const SdkPackage *package, uint64_t catalog_hash);
void scene_open(const SdkPackage *package, uint32_t kind);
void scene_text(uint32_t slot, const char *text);
void scene_number(uint32_t slot, double number);
void scene_bound(uint32_t slot, const char *path);
void scene_data_text(const char *path, const char *text);
void scene_data_number(const char *path, double number);
void scene_data_texts(const char *path, const char *const *texts, uint32_t count);
__attribute__((warn_unused_result)) bool scene_route_changed(JuiRouteChange *change);
void scene_rows(const char *field, const char *const *words, uint32_t count);
__attribute__((warn_unused_result)) SdkNode scene_node(void);
void scene_holds(const char *key, const char *const *texts, uint32_t count);
__attribute__((warn_unused_result)) bool scene_draws(const char *const *texts, uint32_t count);
__attribute__((warn_unused_result)) bool scene_draws_only(const char *text);

#endif
