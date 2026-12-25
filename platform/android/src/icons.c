#include <android/asset_manager.h>
#include <stdint.h>
#include <string.h>

#include "core/host/fonts.h"
#include "internal.h"
#include "platform/android/fetch/fetch.h"
#include "platform/native/driver/driver.h"

struct icons_state {
    AAsset *asset;
    const uint8_t *bytes;
    uint32_t size;
};

static struct icons_state icons;

static bool verified(const uint8_t *bytes, uint32_t length) {
    uint8_t digest[fetch_digest_bytes];
    fetch_sha256(bytes, length, digest);
    return memcmp(digest, android_icons.digest, fetch_digest_bytes) == 0 && fetch_name_matches(android_icons.name, digest);
}

static uint32_t usable_size(AAsset *asset, const uint8_t *bytes) {
    off_t length = bytes == NULL ? 0 : AAsset_getLength(asset);
    bool sized = length > 0 && (uint64_t)length <= UINT32_MAX;
    return sized && verified(bytes, (uint32_t)length) ? (uint32_t)length : 0;
}

void android_icons_open(ANativeActivity *activity) {
    if (icons.asset != NULL || activity->assetManager == NULL) {
        return;
    }
    AAsset *asset = AAssetManager_open(activity->assetManager, android_icons.name, AASSET_MODE_BUFFER);
    const uint8_t *bytes = asset == NULL ? NULL : AAsset_getBuffer(asset);
    uint32_t size = usable_size(asset, bytes);
    if (size == 0) {
        android_note_text("icon font asset unusable", (const uint8_t *)android_icons.name, (uint32_t)strlen(android_icons.name), 0);
        if (asset != NULL) {
            AAsset_close(asset);
        }
        return;
    }
    icons = (struct icons_state){asset, bytes, size};
}

bool android_icons_to_core(void) {
    bool added = icons.bytes != NULL && jui_fonts_add(jui_font_icons, icons.bytes, icons.size);
    if (added) {
        driver_font_noted(jui_font_icons, icons.bytes, icons.size);
    }
    return added;
}
