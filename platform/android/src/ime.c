#define _GNU_SOURCE 1

#include <android/looper.h>
#include <fcntl.h>
#include <jni.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include "internal.h"

enum ime_constants { ime_numbers = 3, ime_hidden = 0, ime_shown = 1, ime_ends = 2, ime_burst = 16 };

struct ime_state {
    JNIEnv *env;
    jobject view;
    jmethodID show;
    int ends[ime_ends];
    uint8_t text[android_text_bytes];
};

static struct ime_state ime = {.ends = {-1, -1}};

static bool cleared(JNIEnv *env, const char *what) {
    if (!(*env)->ExceptionCheck(env)) {
        return false;
    }
    (*env)->ExceptionClear(env);
    android_note(what, 0, 0);
    return true;
}

static void JNICALL deliver(JNIEnv *env, jclass owner, jintArray numbers, jbyteArray text) {
    (void)owner;
    jint values[ime_numbers] = {0, 0, 0};
    jsize length = text == NULL ? 0 : (*env)->GetArrayLength(env, text);
    if (numbers == NULL || (*env)->GetArrayLength(env, numbers) != ime_numbers || length > (jsize)sizeof ime.text) {
        android_note("ime text refused, bytes", length, 0);
        return;
    }
    (*env)->GetIntArrayRegion(env, numbers, 0, ime_numbers, values);
    if (length > 0) {
        (*env)->GetByteArrayRegion(env, text, 0, length, (jbyte *)ime.text);
    }
    if (cleared(env, "ime text unreadable")) {
        return;
    }
    struct input_text record = {android_now_micros(), (uint32_t)values[0], (uint32_t)values[1], (uint32_t)values[2], ime.text, (uint32_t)length};
    android_inbox_close(input_write_text(android_inbox_open(), &record));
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
    ime.show = (*env)->GetMethodID(env, view_class, "show", "(Z)V");
    jobject view = attach == NULL || ime.show == NULL ? NULL : (*env)->CallStaticObjectMethod(env, view_class, attach, activity);
    ime.view = view == NULL ? NULL : (*env)->NewGlobalRef(env, view);
    return !cleared(env, "ime view not attached") && ime.view != NULL;
}

static int on_request(int descriptor, int events, void *data) {
    (void)events;
    (void)data;
    uint8_t requests[ime_burst];
    ssize_t count = read(descriptor, requests, sizeof requests);
    if (count > 0 && ime.view != NULL) {
        (*ime.env)->CallVoidMethod(ime.env, ime.view, ime.show, requests[count - 1] == ime_shown ? JNI_TRUE : JNI_FALSE);
        (void)cleared(ime.env, "ime show failed");
    }
    return 1;
}

static bool listen(void) {
    ALooper *looper = ALooper_forThread();
    if (looper == NULL || pipe2(ime.ends, O_CLOEXEC | O_NONBLOCK) != 0) {
        return false;
    }
    return ALooper_addFd(looper, ime.ends[0], ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, on_request, NULL) == 1;
}

bool android_ime_start(ANativeActivity *activity) {
    ime.env = activity->env;
    jclass view_class = find_view_class(ime.env, activity->clazz);
    bool started = view_class != NULL && bind(ime.env, view_class, activity->clazz) && listen();
    bool accessible = started && android_access_start(ime.env, view_class, ime.view);
    android_note("ime view attached, accessibility", started ? 1 : 0, accessible ? 1 : 0);
    return started;
}

void android_ime_request(bool shown) {
    uint8_t request = shown ? ime_shown : ime_hidden;
    if (ime.ends[1] >= 0 && write(ime.ends[1], &request, sizeof request) != (ssize_t)sizeof request) {
        android_note("ime request dropped", shown ? 1 : 0, 0);
    }
}

void android_ime_stop(void) {
    android_access_stop();
    ALooper *looper = ALooper_forThread();
    if (looper != NULL && ime.ends[0] >= 0) {
        (void)ALooper_removeFd(looper, ime.ends[0]);
    }
    for (uint32_t end = 0; end < ime_ends; end++) {
        if (ime.ends[end] >= 0 && close(ime.ends[end]) != 0) {
            android_note("ime pipe close failed", end, 0);
        }
        ime.ends[end] = -1;
    }
    if (ime.view != NULL) {
        (*ime.env)->DeleteGlobalRef(ime.env, ime.view);
        ime.view = NULL;
    }
}
