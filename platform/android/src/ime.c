#define _GNU_SOURCE 1

#include <android/looper.h>
#include <fcntl.h>
#include <jni.h>
#include <pthread.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include "core/frame/frame.h"
#include "internal.h"

enum ime_constants { ime_numbers = 3, ime_ends = 2, ime_burst = 16, ime_clip_bytes = jui_edit_bytes };

enum ime_signal { ime_hidden, ime_shown, ime_edit, ime_copy, ime_paste, ime_save, ime_signal_count };

struct ime_methods {
    jmethodID show;
    jmethodID edit;
    jmethodID copy;
    jmethodID paste;
    jmethodID save;
};

struct ime_outbox {
    pthread_mutex_t lock;
    uint32_t edit_length;
    uint32_t copy_length;
    uint32_t save_length;
    bool edit_waiting;
    uint8_t edit[input_edit_header_bytes + jui_edit_bytes];
    uint8_t copy[ime_clip_bytes];
    uint8_t save[android_path_bytes + 1];
};

struct ime_state {
    JNIEnv *env;
    jobject view;
    struct ime_methods methods;
    uint8_t text[android_text_bytes];
    uint8_t taken[input_edit_header_bytes + jui_edit_bytes];
};

static struct ime_state ime;
static int request_pipe[ime_ends] = {-1, -1};
static struct ime_outbox outbox = {.lock = PTHREAD_MUTEX_INITIALIZER};

_Static_assert(sizeof ime.taken >= sizeof outbox.save, "a save path fits the taken buffer");

static bool cleared(JNIEnv *env, const char *what) {
    if (!(*env)->ExceptionCheck(env)) {
        return false;
    }
    (*env)->ExceptionClear(env);
    android_note(what, 0, 0);
    return true;
}

static void lock(void) {
    if (pthread_mutex_lock(&outbox.lock) != 0) {
        android_note("ime lock failed", 0, 0);
    }
}

static void unlock(void) {
    if (pthread_mutex_unlock(&outbox.lock) != 0) {
        android_note("ime unlock failed", 0, 0);
    }
}

static bool read_delivery(JNIEnv *env, jintArray numbers, jbyteArray text, struct input_text *record) {
    jint values[ime_numbers] = {0, 0, 0};
    jsize length = text == NULL ? 0 : (*env)->GetArrayLength(env, text);
    if (numbers == NULL || (*env)->GetArrayLength(env, numbers) != ime_numbers || length > (jsize)sizeof ime.text) {
        android_note("ime text refused, bytes", length, 0);
        return false;
    }
    (*env)->GetIntArrayRegion(env, numbers, 0, ime_numbers, values);
    if (length > 0) {
        (*env)->GetByteArrayRegion(env, text, 0, length, (jbyte *)ime.text);
    }
    if (cleared(env, "ime text unreadable")) {
        return false;
    }
    *record = (struct input_text){android_now_micros(), (uint32_t)values[0], (uint32_t)values[1], (uint32_t)values[2], ime.text, (uint32_t)length};
    return true;
}

static void JNICALL deliver(JNIEnv *env, jclass owner, jintArray numbers, jbyteArray text) {
    (void)owner;
    struct input_text record;
    bool read = read_delivery(env, numbers, text, &record);
    struct input_inbox *inbox = android_inbox_open();
    bool wrote = read && input_write_ime(inbox, &record);
    android_inbox_close_edit(wrote);
}

static jclass find_view_class(JNIEnv *env, jobject activity) {
    jclass activity_class = (*env)->GetObjectClass(env, activity);
    jmethodID loader_of = (*env)->GetMethodID(env, activity_class, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject loader = loader_of == NULL ? NULL : (*env)->CallObjectMethod(env, activity, loader_of);
    jclass loader_class = loader == NULL ? NULL : (*env)->GetObjectClass(env, loader);
    jmethodID load = loader_class == NULL ? NULL : (*env)->GetMethodID(env, loader_class, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring name = load == NULL ? NULL : (*env)->NewStringUTF(env, "dev.jui.platform.JuiInput");
    jobject found = name == NULL ? NULL : (*env)->CallObjectMethod(env, loader, load, name);
    return cleared(env, "ime view class not found") ? NULL : (jclass)found;
}

static void *deliver_pointer(void) {
    void (*function)(JNIEnv *, jclass, jintArray, jbyteArray) = deliver;
    void *pointer = NULL;
    memcpy(&pointer, &function, sizeof pointer);
    return pointer;
}

static bool bind(JNIEnv *env, jclass view_class, jobject activity) {
    JNINativeMethod methods[] = {{"deliver", "([I[B)V", deliver_pointer()}};
    if ((*env)->RegisterNatives(env, view_class, methods, 1) != JNI_OK || cleared(env, "ime natives not registered")) {
        return false;
    }
    jmethodID attach = (*env)->GetStaticMethodID(env, view_class, "attach", "(Landroid/app/Activity;)Ldev/jui/platform/JuiInput;");
    struct ime_methods *found = &ime.methods;
    found->show = (*env)->GetMethodID(env, view_class, "show", "(Z)V");
    found->edit = (*env)->GetMethodID(env, view_class, "edit", "([B)V");
    found->copy = (*env)->GetMethodID(env, view_class, "copy", "([B)V");
    found->paste = (*env)->GetMethodID(env, view_class, "paste", "()V");
    found->save = (*env)->GetMethodID(env, view_class, "save", "([B)V");
    bool looked_up = found->show != NULL && found->edit != NULL && found->copy != NULL && found->paste != NULL && found->save != NULL;
    bool complete = attach != NULL && looked_up;
    jobject view = complete ? (*env)->CallStaticObjectMethod(env, view_class, attach, activity) : NULL;
    ime.view = view == NULL ? NULL : (*env)->NewGlobalRef(env, view);
    return !cleared(env, "ime view not attached") && ime.view != NULL;
}

static void call_with_bytes(jmethodID method, const uint8_t *bytes, uint32_t length) {
    JNIEnv *env = ime.env;
    jbyteArray array = (*env)->NewByteArray(env, (jsize)length);
    if (array == NULL || cleared(env, "ime bytes not made")) {
        return;
    }
    (*env)->SetByteArrayRegion(env, array, 0, (jsize)length, (const jbyte *)bytes);
    (*env)->CallVoidMethod(env, ime.view, method, array);
    (void)cleared(env, "ime call failed");
    (*env)->DeleteLocalRef(env, array);
}

static void hand_edit(void) {
    lock();
    uint32_t length = outbox.edit_waiting ? outbox.edit_length : 0;
    memcpy(ime.taken, outbox.edit, length);
    outbox.edit_waiting = false;
    unlock();
    if (length > 0) {
        call_with_bytes(ime.methods.edit, ime.taken, length);
    }
}

static void hand_copy(void) {
    lock();
    uint32_t length = outbox.copy_length;
    memcpy(ime.taken, outbox.copy, length);
    unlock();
    call_with_bytes(ime.methods.copy, ime.taken, length);
}

static void hand_save(void) {
    lock();
    uint32_t length = outbox.save_length;
    memcpy(ime.taken, outbox.save, length);
    unlock();
    call_with_bytes(ime.methods.save, ime.taken, length);
}

static void hand_on(const bool *seen, uint32_t shown) {
    JNIEnv *env = ime.env;
    if (seen[ime_edit]) {
        hand_edit();
    }
    if (seen[ime_hidden] || seen[ime_shown]) {
        (*env)->CallVoidMethod(env, ime.view, ime.methods.show, shown == ime_shown ? JNI_TRUE : JNI_FALSE);
        (void)cleared(env, "ime show failed");
    }
    if (seen[ime_copy]) {
        hand_copy();
    }
    if (seen[ime_paste]) {
        (*env)->CallVoidMethod(env, ime.view, ime.methods.paste);
        (void)cleared(env, "ime paste failed");
    }
    if (seen[ime_save]) {
        hand_save();
    }
}

static int on_request(int descriptor, int events, void *data) {
    (void)events;
    (void)data;
    uint8_t requests[ime_burst];
    bool seen[ime_signal_count] = {false};
    uint32_t shown = ime_hidden;
    ssize_t count = read(descriptor, requests, sizeof requests);
    for (ssize_t index = 0; index < count; index++) {
        uint8_t signal = requests[index] < ime_signal_count ? requests[index] : (uint8_t)ime_hidden;
        seen[signal] = true;
        shown = signal == ime_hidden || signal == ime_shown ? signal : shown;
    }
    if (count > 0 && ime.view != NULL) {
        hand_on(seen, shown);
    }
    return 1;
}

static bool listen(void) {
    ALooper *looper = ALooper_forThread();
    if (looper == NULL || pipe2(request_pipe, O_CLOEXEC | O_NONBLOCK) != 0) {
        return false;
    }
    return ALooper_addFd(looper, request_pipe[0], ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, on_request, NULL) == 1;
}

bool android_ime_start(ANativeActivity *activity) {
    ime.env = activity->env;
    jclass view_class = find_view_class(ime.env, activity->clazz);
    bool started = view_class != NULL && bind(ime.env, view_class, activity->clazz) && listen();
    bool accessible = started && android_access_start(ime.env, view_class, ime.view);
    android_note("ime view attached, accessibility", started ? 1 : 0, accessible ? 1 : 0);
    return started;
}

static void post_signal(uint8_t request) {
    if (request_pipe[1] >= 0 && write(request_pipe[1], &request, sizeof request) != (ssize_t)sizeof request) {
        android_note("ime request dropped", request, 0);
    }
}

void android_ime_request(bool shown) {
    post_signal(shown ? ime_shown : ime_hidden);
}

void android_ime_edit(const uint8_t *bytes, uint32_t length) {
    lock();
    bool fits = length <= sizeof outbox.edit;
    bool same = fits && length == outbox.edit_length && memcmp(outbox.edit, bytes, length) == 0;
    if (fits && !same) {
        memcpy(outbox.edit, bytes, length);
        outbox.edit_length = length;
        outbox.edit_waiting = true;
    }
    unlock();
    if (fits && !same) {
        post_signal(ime_edit);
    }
}

void android_ime_copy(const uint8_t *bytes, uint32_t length) {
    lock();
    outbox.copy_length = length < sizeof outbox.copy ? length : (uint32_t)sizeof outbox.copy;
    memcpy(outbox.copy, bytes, outbox.copy_length);
    unlock();
    post_signal(ime_copy);
}

void android_ime_paste(void) {
    post_signal(ime_paste);
}

void android_ime_save(const char *path, uint32_t mime) {
    uint32_t length = (uint32_t)strnlen(path, android_path_bytes);
    lock();
    outbox.save[0] = (uint8_t)mime;
    memcpy(outbox.save + 1, path, length);
    outbox.save_length = length + 1u;
    unlock();
    post_signal(ime_save);
}

void android_ime_stop(void) {
    android_access_stop();
    ALooper *looper = ALooper_forThread();
    if (looper != NULL && request_pipe[0] >= 0) {
        (void)ALooper_removeFd(looper, request_pipe[0]);
    }
    for (uint32_t end = 0; end < ime_ends; end++) {
        if (request_pipe[end] >= 0 && close(request_pipe[end]) != 0) {
            android_note("ime pipe close failed", end, 0);
        }
        request_pipe[end] = -1;
    }
    if (ime.view != NULL) {
        (*ime.env)->DeleteGlobalRef(ime.env, ime.view);
        ime.view = NULL;
    }
}
