#include <dlfcn.h>
#include <stddef.h>
#include <string.h>

#include "internal.h"

bool android_cleared(JNIEnv *env, const char *what) {
    if (!(*env)->ExceptionCheck(env)) {
        return false;
    }
    (*env)->ExceptionClear(env);
    android_note(what, 0, 0);
    return true;
}

static jmethodID method_of(JNIEnv *env, jobject target, const char *name, const char *signature) {
    jclass type = target == NULL ? NULL : (*env)->GetObjectClass(env, target);
    jmethodID method = type == NULL ? NULL : (*env)->GetMethodID(env, type, name, signature);
    (*env)->DeleteLocalRef(env, type);
    return method;
}

jobject android_call_object(JNIEnv *env, jobject target, const char *name, const char *signature) {
    jmethodID method = method_of(env, target, name, signature);
    return method == NULL ? NULL : (*env)->CallObjectMethod(env, target, method);
}

uint32_t android_call_number(JNIEnv *env, jobject target, const char *name) {
    jmethodID method = method_of(env, target, name, "()I");
    jint value = method == NULL ? 0 : (*env)->CallIntMethod(env, target, method);
    return value > 0 ? (uint32_t)value : 0u;
}

const char *android_load_symbols(void *library, const char *names, void *table, uint32_t count) {
    const char *name = names;
    uint8_t *slot = table;
    for (uint32_t i = 0; i < count; i++) {
        void *symbol = dlsym(library, name);
        if (symbol == NULL) {
            return name;
        }
        memcpy(slot + i * sizeof symbol, &symbol, sizeof symbol);
        name += strlen(name) + 1;
    }
    return NULL;
}
