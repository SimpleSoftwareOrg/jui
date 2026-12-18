#ifndef JUI_PLATFORM_ANDROID_INTERNAL_H
#define JUI_PLATFORM_ANDROID_INTERNAL_H

#include <android/input.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <stdbool.h>
#include <stdint.h>

#include "platform/android/input/input.h"
#include "platform/android/lifecycle/lifecycle.h"
#include "render/render.h"

enum android_limits { android_instance_capacity = 768, android_property_bytes = 92, android_text_bytes = 4096 };

struct android_touch {
    bool seen;
    bool pressed;
    float across;
    float down;
    uint32_t records;
};

void android_note(const char *what, int64_t first, int64_t second);
void android_note_text(const char *what, const uint8_t *bytes, uint32_t length, int64_t number);
bool android_property_on(const char *name);
uint64_t android_now_micros(void);

bool android_thread_start(void);
void android_thread_post(uint32_t kind, uint32_t width, uint32_t height);
void android_thread_post_window(ANativeWindow *window);
void android_thread_wait(void);
void android_thread_stop(void);
void android_thread_set_density(uint32_t density);
struct input_inbox *android_inbox_open(void);
void android_inbox_close(bool wrote);

bool android_ime_start(ANativeActivity *activity);
void android_ime_request(bool shown);
void android_ime_stop(void);

void android_input_attach(AInputQueue *queue);
void android_input_detach(AInputQueue *queue);

bool present_attach(ANativeWindow *window, uint32_t width, uint32_t height);
void present_release(void);
bool present_frame(const struct render_list *list, const struct render_atlas *atlas);
void present_stop(void);

bool android_vulkan_start(uint32_t width, uint32_t height, const struct render_atlas *atlas);
bool android_vulkan_draw(const struct render_list *list);
const uint8_t *android_vulkan_pixels(void);
void android_vulkan_stop(void);

void demo_build(struct render_list *list, const struct android_touch *touch);
const struct render_atlas *demo_atlas(void);

#endif
