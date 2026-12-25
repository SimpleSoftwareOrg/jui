#include <jni.h>
#include <string.h>
#include <unistd.h>

#include "core/a11y/a11y.h"
#include "internal.h"

enum access_constants {
    access_burst = 16,
    access_signal = 1,
    access_hover_move = 7,
    access_hover_enter = 9,
    access_hover_exit = 10,
    access_method_count = 3
};

struct access_methods {
    jmethodID update;
    jmethodID hover;
    jmethodID inset;
};

_Static_assert(sizeof(struct access_methods) == access_method_count * sizeof(jmethodID), "access_methods holds method identifiers");

struct access_state {
    pthread_mutex_t lock;
    JNIEnv *env;
    jobject view;
    struct access_methods methods;
    bool waiting;
    bool late;
    bool more;
    uint32_t length;
    _Alignas(8) uint8_t bytes[jui_a11y_update_bytes];
};

static struct access_state bridge = {.lock = PTHREAD_MUTEX_INITIALIZER};
static int update_pipe[android_pipe_ends] = {-1, -1};

static void lock(void) {
    android_lock(&bridge.lock);
}

static void unlock(void) {
    android_unlock(&bridge.lock);
}

static jboolean JNICALL act(JNIEnv *env, jclass owner, jint node, jint action) {
    (void)env;
    (void)owner;
    bool written = input_write_action(android_inbox_open(), android_now_micros(), (uint32_t)node, (uint32_t)action);
    android_inbox_close(written);
    return written ? JNI_TRUE : JNI_FALSE;
}

_Static_assert(records_a11y_focus == 1 && records_a11y_activate == 2, "JuiAccess.java names these two");
_Static_assert(records_a11y_dismiss == 6, "JuiAccess.java names this too");
_Static_assert(sdk_a11y_read_only == 512 && sdk_role_grid == 27, "JuiAccess.java names this flag and role");
_Static_assert(records_a11y_scroll_forward == 7 && records_a11y_scroll_backward == 8, "JuiAccess.java names these two too");
_Static_assert(sdk_a11y_reads_on == 33554432 && sdk_a11y_reads_back == 67108864, "JuiAccess.java names these flags");

static void *act_pointer(void) {
    jboolean (*function)(JNIEnv *, jclass, jint, jint) = act;
    void *pointer = NULL;
    memcpy(&pointer, &function, sizeof pointer);
    return pointer;
}

static jbyteArray take_update(JNIEnv *env, bool *late, bool *more) {
    lock();
    jbyteArray array = bridge.waiting ? (*env)->NewByteArray(env, (jsize)bridge.length) : NULL;
    if (array != NULL) {
        (*env)->SetByteArrayRegion(env, array, 0, (jsize)bridge.length, (const jbyte *)bridge.bytes);
    }
    bridge.waiting = false;
    *late = bridge.late;
    *more = bridge.more;
    bridge.late = false;
    unlock();
    return array;
}

static int on_update(int descriptor, int events, void *data) {
    (void)events;
    (void)data;
    uint8_t signals[access_burst];
    bool late = false;
    bool more = false;
    if (read(descriptor, signals, sizeof signals) <= 0 || bridge.view == NULL) {
        return 1;
    }
    jbyteArray array = take_update(bridge.env, &late, &more);
    if (array != NULL && !android_cleared(bridge.env, "access update unreadable")) {
        (*bridge.env)->CallVoidMethod(bridge.env, bridge.view, bridge.methods.update, array, more ? JNI_TRUE : JNI_FALSE);
        (void)android_cleared(bridge.env, "access update failed");
        (*bridge.env)->DeleteLocalRef(bridge.env, array);
    }
    if (late) {
        android_thread_wake();
    }
    return 1;
}

bool android_access_start(JNIEnv *env, jclass view_class, jobject view) {
    static const char pairs[] = "access\0([BZ)V\0hover\0(IFF)Z\0inset\0(II)V\0";
    JNINativeMethod methods[] = {{"act", "(II)Z", act_pointer()}};
    if ((*env)->RegisterNatives(env, view_class, methods, 1) != JNI_OK || android_cleared(env, "access natives not registered")) {
        return false;
    }
    bool found = android_find_methods(env, view_class, pairs, &bridge.methods);
    if (android_cleared(env, "access methods not found") || !found || !android_listen(update_pipe, on_update)) {
        return false;
    }
    lock();
    bridge.env = env;
    bridge.view = view;
    bridge.waiting = false;
    bridge.late = false;
    unlock();
    return true;
}

bool android_access_ready(void) {
    lock();
    bool ready = bridge.view != NULL && !bridge.waiting;
    bridge.late = bridge.late || bridge.waiting;
    unlock();
    return ready;
}

void android_access_push(const uint8_t *bytes, uint32_t length, bool more) {
    uint8_t signal = access_signal;
    lock();
    bool fits = length <= sizeof bridge.bytes && bridge.view != NULL;
    if (fits) {
        memcpy(bridge.bytes, bytes, length);
        bridge.length = length;
        bridge.more = more;
        bridge.waiting = true;
    }
    unlock();
    if (!fits || write(update_pipe[1], &signal, sizeof signal) != (ssize_t)sizeof signal) {
        android_note("access update dropped, bytes", length, fits ? 1 : 0);
    }
}

bool android_access_hover(const AInputEvent *event) {
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION || bridge.view == NULL) {
        return false;
    }
    uint32_t masked = (uint32_t)AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    if (masked != access_hover_move && masked != access_hover_enter && masked != access_hover_exit) {
        return false;
    }
    jboolean taken = (*bridge.env)->CallBooleanMethod(bridge.env, bridge.view, bridge.methods.hover, (jint)masked, AMotionEvent_getX(event, 0),
                                                      AMotionEvent_getY(event, 0));
    return !android_cleared(bridge.env, "access hover failed") && taken == JNI_TRUE;
}

void android_access_origin(uint32_t left, uint32_t top) {
    if (bridge.view == NULL) {
        return;
    }
    (*bridge.env)->CallVoidMethod(bridge.env, bridge.view, bridge.methods.inset, (jint)left, (jint)top);
    (void)android_cleared(bridge.env, "access inset failed");
}

void android_access_stop(void) {
    android_listen_end(update_pipe);
    lock();
    bridge.view = NULL;
    bridge.waiting = false;
    unlock();
}
