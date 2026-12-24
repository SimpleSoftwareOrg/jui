#include <android/configuration.h>
#include <stddef.h>

#include "internal.h"

enum {
    phone_side_dp = 600
};

static void screen_of(ANativeActivity *activity) {
    AConfiguration *configuration = AConfiguration_new();
    if (configuration == NULL) {
        android_thread_set_screen(0, records_device_other);
        return;
    }
    AConfiguration_fromAssetManager(configuration, activity->assetManager);
    int32_t density = AConfiguration_getDensity(configuration);
    int32_t side = AConfiguration_getSmallestScreenWidthDp(configuration);
    AConfiguration_delete(configuration);
    bool phone = side > 0 && side < phone_side_dp;
    android_thread_set_screen(density > 0 ? (uint32_t)density : 0u, records_device_window | (phone ? records_device_phone : records_device_other));
}

static void post(uint32_t kind) {
    android_thread_post(kind, 0, 0);
}

static void on_start(ANativeActivity *activity) {
    (void)activity;
    post(lifecycle_started);
    android_agent_show(true);
}

static void on_resume(ANativeActivity *activity) {
    (void)activity;
    post(lifecycle_resumed);
}

static void on_pause(ANativeActivity *activity) {
    (void)activity;
    post(lifecycle_paused);
}

static void on_stop(ANativeActivity *activity) {
    (void)activity;
    post(lifecycle_stopped);
    android_agent_show(false);
}

static void on_destroy(ANativeActivity *activity) {
    (void)activity;
    android_thread_stop();
    android_agent_stop();
    android_ime_stop();
}

static void on_content_rect(ANativeActivity *activity, const ARect *rect) {
    struct android_content margins = {0};
    if (!android_window_insets(activity, &margins)) {
        margins.top = rect->top > 0 ? (uint32_t)rect->top : 0u;
        margins.left = rect->left > 0 ? (uint32_t)rect->left : 0u;
    }
    margins.floor = rect->bottom > 0 ? (uint32_t)rect->bottom : 0u;
    android_note("content rect", rect->right - rect->left, rect->bottom - rect->top);
    android_note("window insets, left and top", margins.left, margins.top);
    android_note("window insets, right and bottom", margins.right, margins.bottom);
    android_thread_set_content(&margins);
    android_access_origin(margins.left, margins.top);
}

static void on_focus(ANativeActivity *activity, int focused) {
    (void)activity;
    post(focused != 0 ? lifecycle_focus_gained : lifecycle_focus_lost);
}

static void on_window_created(ANativeActivity *activity, ANativeWindow *window) {
    (void)activity;
    android_thread_post_window(window);
}

static void on_window_resized(ANativeActivity *activity, ANativeWindow *window) {
    (void)activity;
    int32_t width = ANativeWindow_getWidth(window);
    int32_t height = ANativeWindow_getHeight(window);
    android_thread_post(lifecycle_window_resized, width > 0 ? (uint32_t)width : 0u, height > 0 ? (uint32_t)height : 0u);
}

static void on_redraw_needed(ANativeActivity *activity, ANativeWindow *window) {
    (void)activity;
    (void)window;
    post(lifecycle_redraw);
    android_thread_wait();
}

static void on_window_destroyed(ANativeActivity *activity, ANativeWindow *window) {
    (void)activity;
    (void)window;
    post(lifecycle_window_lost);
    android_thread_wait();
}

static void on_queue_created(ANativeActivity *activity, AInputQueue *queue) {
    (void)activity;
    android_input_attach(queue);
}

static void on_queue_destroyed(ANativeActivity *activity, AInputQueue *queue) {
    (void)activity;
    android_input_detach(queue);
}

static void on_configuration(ANativeActivity *activity) {
    screen_of(activity);
    post(lifecycle_redraw);
}

static void *on_save(ANativeActivity *activity, size_t *size) {
    (void)activity;
    *size = 0;
    return NULL;
}

static void install(ANativeActivityCallbacks *callbacks) {
    callbacks->onStart = on_start;
    callbacks->onResume = on_resume;
    callbacks->onSaveInstanceState = on_save;
    callbacks->onPause = on_pause;
    callbacks->onStop = on_stop;
    callbacks->onDestroy = on_destroy;
    callbacks->onWindowFocusChanged = on_focus;
    callbacks->onNativeWindowCreated = on_window_created;
    callbacks->onNativeWindowResized = on_window_resized;
    callbacks->onNativeWindowRedrawNeeded = on_redraw_needed;
    callbacks->onNativeWindowDestroyed = on_window_destroyed;
    callbacks->onInputQueueCreated = on_queue_created;
    callbacks->onInputQueueDestroyed = on_queue_destroyed;
    callbacks->onConfigurationChanged = on_configuration;
    callbacks->onContentRectChanged = on_content_rect;
}

void ANativeActivity_onCreate(ANativeActivity *activity, void *saved_state, size_t saved_state_size) {
    (void)saved_state;
    (void)saved_state_size;
    install(activity->callbacks);
    screen_of(activity);
    if (!android_ime_start(activity)) {
        android_note("no text input, keys only", 0, 0);
    }
    android_fonts_start(activity);
    android_icons_open(activity);
    if (!android_agent_start(true)) {
        android_note("agent link failed to start", 0, 0);
    }
    if (!android_thread_start()) {
        android_note("render thread failed to start", 0, 0);
        ANativeActivity_finish(activity);
    }
}
