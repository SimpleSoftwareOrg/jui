#include "internal.h"

enum insets_side { side_left, side_top, side_right, side_bottom, side_count };

static const char *const inset_methods[side_count] = {"getSystemWindowInsetLeft", "getSystemWindowInsetTop", "getSystemWindowInsetRight",
                                                     "getSystemWindowInsetBottom"};

static jobject call_object(JNIEnv *env, jobject target, const char *name, const char *signature) {
    if (target == NULL) {
        return NULL;
    }
    jclass type = (*env)->GetObjectClass(env, target);
    jmethodID method = type == NULL ? NULL : (*env)->GetMethodID(env, type, name, signature);
    jobject result = method == NULL ? NULL : (*env)->CallObjectMethod(env, target, method);
    (*env)->DeleteLocalRef(env, type);
    return result;
}

static uint32_t call_side(JNIEnv *env, jobject insets, const char *name) {
    jclass type = (*env)->GetObjectClass(env, insets);
    jmethodID method = type == NULL ? NULL : (*env)->GetMethodID(env, type, name, "()I");
    jint value = method == NULL ? 0 : (*env)->CallIntMethod(env, insets, method);
    (*env)->DeleteLocalRef(env, type);
    return value > 0 ? (uint32_t)value : 0u;
}

static jobject root_insets(JNIEnv *env, jobject activity) {
    jobject window = call_object(env, activity, "getWindow", "()Landroid/view/Window;");
    jobject decor = call_object(env, window, "getDecorView", "()Landroid/view/View;");
    jobject insets = call_object(env, decor, "getRootWindowInsets", "()Landroid/view/WindowInsets;");
    (*env)->DeleteLocalRef(env, decor);
    (*env)->DeleteLocalRef(env, window);
    return insets;
}

bool android_window_insets(ANativeActivity *activity, struct android_content *margins) {
    JNIEnv *env = activity->env;
    jobject insets = root_insets(env, activity->clazz);
    uint32_t sides[side_count] = {0};
    for (uint32_t side = 0; insets != NULL && side < side_count; side++) {
        sides[side] = call_side(env, insets, inset_methods[side]);
    }
    bool failed = (*env)->ExceptionCheck(env);
    if (failed) {
        (*env)->ExceptionClear(env);
    }
    (*env)->DeleteLocalRef(env, insets);
    *margins = (struct android_content){sides[side_left], sides[side_top], sides[side_right], sides[side_bottom], 0};
    return insets != NULL && !failed;
}
