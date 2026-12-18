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
#include "text/layout/layout.h"

enum android_limits { android_instance_capacity = 768, android_property_bytes = 92, android_text_bytes = 4096 };

enum android_font_limits {
    android_chunk_count = 6,
    android_script_count = 3,
    android_path_bytes = 512,
    android_reply_bytes = 65536,
    android_field_bytes = 1024,
    android_preedit_bytes = 256
};

struct android_chunk {
    const char *name;
    const char *digest;
};

struct android_mapped {
    void *base;
    const uint8_t *bytes;
    uint32_t size;
};

struct android_body {
    const uint8_t *bytes;
    uint32_t length;
};

struct android_touch {
    bool seen;
    bool pressed;
    float across;
    float down;
    uint32_t records;
};

void android_note(const char *what, int64_t first, int64_t second);
void android_note_text(const char *what, const uint8_t *bytes, uint32_t length, int64_t number);
void android_note_codepoint(const char *what, uint32_t codepoint);
bool android_property_text(const char *name, char *value, uint32_t size);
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

void present_atlas(const struct render_atlas *atlas, const struct render_area *dirty);

bool android_vulkan_start(uint32_t width, uint32_t height, const struct render_atlas *atlas);
bool android_vulkan_atlas(const struct render_atlas *atlas, const struct render_area *dirty);
bool android_vulkan_draw(const struct render_list *list);
const uint8_t *android_vulkan_pixels(void);
void android_vulkan_stop(void);

void demo_build(struct render_list *list, const struct android_touch *touch, uint32_t density);
void demo_type(const struct input_text *text);
bool demo_waiting(void);
bool demo_dirty(struct render_area *area);
const struct render_atlas *demo_atlas(void);

extern const struct android_chunk android_chunks[android_chunk_count];
bool android_cache_start(ANativeActivity *activity);
bool android_chunk_load(const struct android_chunk *chunk, struct android_mapped *mapped);
bool android_map_file(const char *path, struct android_mapped *mapped);
void android_unmap(struct android_mapped *mapped);
bool android_fetch(const char *path, struct android_body *body);
bool android_match(uint32_t codepoint, char *path, uint32_t size);

void android_fonts_start(ANativeActivity *activity);
bool android_fonts_ready(void);
bool android_fonts_attach(struct text_atlas *atlas);
const struct text_font *android_font_regular(void);
const struct text_font *android_font_medium(void);
uint32_t android_fonts_cover(struct text_atlas *atlas, struct text_span text, uint8_t *shown, uint32_t capacity);

#endif
