#define _GNU_SOURCE 1

#include <android/looper.h>
#include <fcntl.h>
#include <jni.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include "core/a11y/a11y.h"
#include "internal.h"

enum access_constants {
    access_ends = 2,
    access_burst = 16,
    access_signal = 1,
    access_hover_move = 7,
    access_hover_enter = 9,
    access_hover_exit = 10
};

struct access_state {
    pthread_mutex_t lock;
    JNIEnv *env;
    jobject view;
    jmethodID update;
    jmethodID hover;
    jmethodID inset;
    bool waiting;
    bool late;
    bool more;
    uint32_t length;
    _Alignas(8) uint8_t bytes[jui_a11y_update_bytes];
};

static struct access_state bridge = {.lock = PTHREAD_MUTEX_INITIALIZER};
static int update_pipe[access_ends] = {-1, -1};

static void lock(void) {
    if (pthread_mutex_lock(&bridge.lock) != 0) {
        android_note("access lock failed", 0, 0);
    }
}

static void unlock(void) {
    if (pthread_mutex_unlock(&bridge.lock) != 0) {
        android_note("access unlock failed", 0, 0);
    }
}

static bool cleared(JNIEnv *env, const char *what) {
    if (!(*env)->ExceptionCheck(env)) {
        return false;
    }
    (*env)->ExceptionClear(env);
    android_note(what, 0, 0);
    return true;
}

static jboolean JNICALL act(JNIEnv *env, jclass owner, jint node, jint action) {
    (void)env;
    (void)owner;
    bool written = input_write_action(android_inbox_open(), android_now_micros(), (uint32_t)node, (uint32_t)action);
    android_inbox_close(written);
    return written ? JNI_TRUE : JNI_FALSE;
}

_Static_assert(records_a11y_focus == 1 && records_a11y_activate == 2, "JuiAccess.java names these two");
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
    if (array != NULL && !cleared(bridge.env, "access update unreadable")) {
        (*bridge.env)->CallVoidMethod(bridge.env, bridge.view, bridge.update, array, more ? JNI_TRUE : JNI_FALSE);
        (void)cleared(bridge.env, "access update failed");
        (*bridge.env)->DeleteLocalRef(bridge.env, array);
    }
    if (late) {
        android_thread_wake();
    }
    return 1;
}

static bool listen(void) {
    ALooper *looper = ALooper_forThread();
    if (looper == NULL || pipe2(update_pipe, O_CLOEXEC | O_NONBLOCK) != 0) {
        return false;
    }
    return ALooper_addFd(looper, update_pipe[0], ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, on_update, NULL) == 1;
}

bool android_access_start(JNIEnv *env, jclass view_class, jobject view) {
    JNINativeMethod methods[] = {{"act", "(II)Z", act_pointer()}};
    if ((*env)->RegisterNatives(env, view_class, methods, 1) != JNI_OK || cleared(env, "access natives not registered")) {
        return false;
    }
    bridge.update = (*env)->GetMethodID(env, view_class, "access", "([BZ)V");
    bridge.hover = (*env)->GetMethodID(env, view_class, "hover", "(IFF)Z");
    bridge.inset = (*env)->GetMethodID(env, view_class, "inset", "(II)V");
    bool found = bridge.update != NULL && bridge.hover != NULL && bridge.inset != NULL;
    if (cleared(env, "access methods not found") || !found || !listen()) {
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
    jboolean taken = (*bridge.env)->CallBooleanMethod(bridge.env, bridge.view, bridge.hover, (jint)masked, AMotionEvent_getX(event, 0),
                                                      AMotionEvent_getY(event, 0));
    return !cleared(bridge.env, "access hover failed") && taken == JNI_TRUE;
}

void android_access_origin(uint32_t left, uint32_t top) {
    if (bridge.view == NULL) {
        return;
    }
    (*bridge.env)->CallVoidMethod(bridge.env, bridge.view, bridge.inset, (jint)left, (jint)top);
    (void)cleared(bridge.env, "access inset failed");
}

void android_access_stop(void) {
    ALooper *looper = ALooper_forThread();
    if (looper != NULL && update_pipe[0] >= 0) {
        (void)ALooper_removeFd(looper, update_pipe[0]);
    }
    for (uint32_t end = 0; end < access_ends; end++) {
        if (update_pipe[end] >= 0 && close(update_pipe[end]) != 0) {
            android_note("access pipe close failed", end, 0);
        }
        update_pipe[end] = -1;
    }
    lock();
    bridge.view = NULL;
    bridge.waiting = false;
    unlock();
}
