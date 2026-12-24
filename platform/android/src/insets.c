#include "internal.h"

enum insets_side { side_left, side_top, side_right, side_bottom, side_count };

static const char *const inset_methods[side_count] = {"getSystemWindowInsetLeft", "getSystemWindowInsetTop", "getSystemWindowInsetRight",
                                                     "getSystemWindowInsetBottom"};

static jobject root_insets(JNIEnv *env, jobject activity) {
    jobject window = android_call_object(env, activity, "getWindow", "()Landroid/view/Window;");
    jobject decor = android_call_object(env, window, "getDecorView", "()Landroid/view/View;");
    jobject insets = android_call_object(env, decor, "getRootWindowInsets", "()Landroid/view/WindowInsets;");
    (*env)->DeleteLocalRef(env, decor);
    (*env)->DeleteLocalRef(env, window);
    return insets;
}

bool android_window_insets(ANativeActivity *activity, struct android_content *margins) {
    JNIEnv *env = activity->env;
    jobject insets = root_insets(env, activity->clazz);
    uint32_t sides[side_count] = {0};
    for (uint32_t side = 0; insets != NULL && side < side_count; side++) {
        sides[side] = android_call_number(env, insets, inset_methods[side]);
    }
    bool failed = (*env)->ExceptionCheck(env);
    if (failed) {
        (*env)->ExceptionClear(env);
    }
    (*env)->DeleteLocalRef(env, insets);
    *margins = (struct android_content){sides[side_left], sides[side_top], sides[side_right], sides[side_bottom], 0};
    return insets != NULL && !failed;
}
