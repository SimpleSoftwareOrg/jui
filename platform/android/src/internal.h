#ifndef JUI_PLATFORM_ANDROID_INTERNAL_H
#define JUI_PLATFORM_ANDROID_INTERNAL_H

#include <android/input.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <jni.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

#include "core/frame/calls.h"
#include "platform/android/fetch/fetch.h"
#include "platform/android/input/input.h"
#include "platform/android/lifecycle/lifecycle.h"
#include "render/render.h"
#include "text/layout/layout.h"

enum android_limits { android_property_bytes = 92, android_text_bytes = 4352, android_pipe_ends = 2 };

enum android_font_limits {
    android_chunk_count = 6,
    android_script_count = 3,
    android_path_bytes = 512,
    android_field_bytes = 1024,
    android_preedit_bytes = 256
};

struct android_chunk {
    const char *name;
    uint8_t digest[fetch_digest_bytes];
};

struct android_mapped {
    void *base;
    const uint8_t *bytes;
    uint32_t size;
};

struct android_content {
    uint32_t left;
    uint32_t top;
    uint32_t right;
    uint32_t bottom;
    uint32_t floor;
};

struct android_origin {
    uint32_t left;
    uint32_t top;
};

void android_note(const char *what, int64_t first, int64_t second);
void android_note_text(const char *what, const uint8_t *bytes, uint32_t length, int64_t number);
void android_note_codepoint(const char *what, uint32_t codepoint);
bool android_property_text(const char *name, char *value, uint32_t size);
bool android_property_on(const char *name);
uint64_t android_now_micros(void);
uint64_t android_wall_millis(void);

struct android_queue {
    pthread_mutex_t lock;
    pthread_cond_t wake;
    pthread_cond_t handled_signal;
    struct lifecycle_mailbox mailbox;
    uint32_t posted;
};

void android_lock(pthread_mutex_t *mutex);
void android_unlock(pthread_mutex_t *mutex);
bool android_listen(int *ends, ALooper_callbackFunc heard);
void android_listen_end(int *ends);
void android_signal(int descriptor, uint8_t request);
void android_queue_post(struct android_queue *queue, const struct lifecycle_event *event, const bool *running);

bool android_cleared(JNIEnv *env, const char *what);
jobject android_call_object(JNIEnv *env, jobject target, const char *name, const char *signature);
uint32_t android_call_number(JNIEnv *env, jobject target, const char *name);
const char *android_load_symbols(void *library, const char *names, void *table, uint32_t count);
bool android_find_methods(JNIEnv *env, jclass type, const char *pairs, void *table);

bool android_thread_start(void);
void android_thread_post(uint32_t kind, uint32_t width, uint32_t height);
void android_thread_post_window(ANativeWindow *window);
void android_thread_wait(void);
void android_thread_stop(void);
void android_thread_set_screen(uint32_t density, uint32_t device);
void android_thread_wake(void);
void android_thread_set_content(const struct android_content *content);
bool android_window_insets(ANativeActivity *activity, struct android_content *margins);
struct input_inbox *android_inbox_open(void);
void android_inbox_close(bool wrote);
void android_inbox_close_edit(bool wrote);
uint32_t android_thread_edits(void);
uint32_t android_thread_typed(void);

bool android_ime_start(ANativeActivity *activity);
void android_ime_request(bool shown);
void android_ime_edit(const uint8_t *bytes, uint32_t length);
void android_ime_copy(const uint8_t *bytes, uint32_t length);
void android_ime_paste(void);
void android_ime_save(const char *path, uint32_t mime);
void android_ime_stop(void);

bool android_access_start(JNIEnv *env, jclass view_class, jobject view);
bool android_access_ready(void);
void android_access_push(const uint8_t *bytes, uint32_t length, bool more);
bool android_access_hover(const AInputEvent *event);
void android_access_origin(uint32_t left, uint32_t top);
void android_access_stop(void);

void android_input_attach(AInputQueue *queue);
void android_input_detach(AInputQueue *queue);

bool present_attach(ANativeWindow *window, uint32_t width, uint32_t height, const struct render_atlas *atlas);
bool present_vulkan(void);
uint32_t present_epoch(void);
void present_release(void);
bool present_frame(const struct render_list *list, const struct render_atlas *atlas, const struct android_origin *origin);
void present_stop(void);
void present_atlas(const struct render_atlas *atlas, const struct render_area *dirty);
bool present_tile(const struct text_atlas_upload *tile);
bool present_part(const struct render_list *list);

bool android_vulkan_start(uint32_t width, uint32_t height, const struct render_atlas *atlas);
bool android_vulkan_atlas(const struct render_atlas *atlas, const struct render_area *dirty);
bool android_vulkan_tile(const struct text_atlas_upload *tile);
bool android_vulkan_part(const struct render_list *list);
bool android_vulkan_draw(const struct render_list *list);
const uint8_t *android_vulkan_pixels(void);
void android_vulkan_stop(void);


extern const struct android_chunk android_chunks[android_chunk_count];
extern const struct android_chunk android_icons;
bool android_cache_start(ANativeActivity *activity);
const char *android_cache_saves(void);
void android_save_chunk(const JuiSaveChunk *chunk);
void android_route_changed(uint32_t how, const uint8_t *text, uint32_t length);
bool android_route_back(struct input_inbox *inbox, uint64_t time);
bool android_chunk_load(const struct android_chunk *chunk, struct android_mapped *mapped);
bool android_map_file(const char *path, struct android_mapped *mapped);
void android_unmap(struct android_mapped *mapped);

bool android_agent_start(bool session);
void android_agent_show(bool shown);
void android_agent_upload(const char *screen);
void android_agent_stop(void);

void frame_start(void);
void frame_atlas(bool gpu);
void frame_begin(void);
const struct render_list *frame_build(bool *fresh);
bool android_match(uint32_t codepoint, char *path, uint32_t size);

void android_fonts_start(ANativeActivity *activity);
bool android_fonts_step(void);
uint64_t android_fonts_next_at(void);
bool android_fonts_ready(void);
bool android_fonts_attach(struct text_atlas *atlas);
const struct text_font *android_font_regular(void);
const struct text_font *android_font_medium(void);
uint32_t android_fonts_to_core(void);
void android_icons_open(ANativeActivity *activity);
bool android_icons_to_core(void);
bool android_fonts_fallback_found(struct text_span text);
bool android_fonts_fallback_to_core(void);
uint32_t android_fonts_cover(struct text_atlas *atlas, struct text_span text, uint8_t *shown, uint32_t capacity);

#endif
