#include <android/looper.h>
#include <stddef.h>

#include "internal.h"

enum events_constants { looper_ident_input = 1, nanos_per_micro = 1000 };

static uint64_t micros(int64_t nanos) {
    return nanos > 0 ? (uint64_t)nanos / nanos_per_micro : 0u;
}

static bool motion_pointer(struct input_inbox *inbox, const AInputEvent *event, size_t index) {
    uint32_t masked = (uint32_t)AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    struct input_pointer pointer = {
        .time = micros(AMotionEvent_getEventTime(event)),
        .action = masked,
        .pointer = (uint32_t)AMotionEvent_getPointerId(event, index),
        .across = AMotionEvent_getX(event, index),
        .down = AMotionEvent_getY(event, index),
        .scroll_across = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_HSCROLL, index),
        .scroll_down = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_VSCROLL, index),
        .buttons = (uint32_t)AMotionEvent_getButtonState(event),
        .tool = (uint32_t)AMotionEvent_getToolType(event, index),
        .meta = (uint32_t)AMotionEvent_getMetaState(event),
    };
    return input_write_pointer(inbox, &pointer);
}

static bool motion(struct input_inbox *inbox, const AInputEvent *event) {
    int32_t action = AMotionEvent_getAction(event);
    uint32_t masked = (uint32_t)action & AMOTION_EVENT_ACTION_MASK;
    size_t count = AMotionEvent_getPointerCount(event);
    if (masked == input_action_pointer_down || masked == input_action_pointer_up) {
        size_t index = ((uint32_t)action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
        return index < count && motion_pointer(inbox, event, index);
    }
    bool written = count > 0;
    for (size_t index = 0; index < count; index++) {
        written = motion_pointer(inbox, event, index) && written;
    }
    return written;
}

static bool routed_back;

static bool went_back(struct input_inbox *inbox, const struct input_key *pressed) {
    if (pressed->keycode != AKEYCODE_BACK) {
        return false;
    }
    if (!pressed->pressed || pressed->repeat > 0) {
        bool swallowed = routed_back;
        routed_back = routed_back && pressed->pressed;
        return swallowed;
    }
    routed_back = android_route_back(inbox, pressed->time);
    return routed_back;
}

static bool key(struct input_inbox *inbox, const AInputEvent *event) {
    int32_t action = AKeyEvent_getAction(event);
    if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP) {
        return false;
    }
    struct input_key pressed = {
        .time = micros(AKeyEvent_getEventTime(event)),
        .pressed = action == AKEY_EVENT_ACTION_DOWN,
        .keycode = (uint32_t)AKeyEvent_getKeyCode(event),
        .meta = (uint32_t)AKeyEvent_getMetaState(event),
        .repeat = (uint32_t)AKeyEvent_getRepeatCount(event),
    };
    return went_back(inbox, &pressed) || input_write_press(inbox, &pressed);
}

static bool translate(const AInputEvent *event) {
    if (android_access_hover(event)) {
        return true;
    }
    struct input_inbox *inbox = android_inbox_open();
    bool handled = false;
    int32_t type = AInputEvent_getType(event);
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        handled = motion(inbox, event);
    } else if (type == AINPUT_EVENT_TYPE_KEY) {
        handled = key(inbox, event);
    }
    android_inbox_close(handled);
    return handled;
}

static int on_input(int descriptor, int events, void *data) {
    (void)descriptor;
    (void)events;
    AInputQueue *queue = data;
    AInputEvent *event = NULL;
    while (AInputQueue_getEvent(queue, &event) >= 0) {
        if (AInputQueue_preDispatchEvent(queue, event) != 0) {
            continue;
        }
        AInputQueue_finishEvent(queue, event, translate(event) ? 1 : 0);
    }
    return 1;
}

void android_input_attach(AInputQueue *queue) {
    ALooper *looper = ALooper_forThread();
    if (looper == NULL) {
        android_note("no looper on the main thread", 0, 0);
        return;
    }
    AInputQueue_attachLooper(queue, looper, looper_ident_input, on_input, queue);
}

void android_input_detach(AInputQueue *queue) {
    AInputQueue_detachLooper(queue);
}
