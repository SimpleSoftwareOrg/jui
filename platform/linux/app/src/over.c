#include "platform/linux/app/src/over.h"

enum app_over_place app_over_step(struct app_over *over, bool content, bool left_button, bool pressed) {
    bool held = over->held;
    bool frame_held = over->frame_held;
    bool was = over->inside;
    if (left_button) {
        over->held = pressed && content && !frame_held;
        over->frame_held = pressed && !content && !held;
    }
    over->inside = !frame_held && (content || held);
    if (over->inside) {
        return app_over_page;
    }
    return was ? app_over_left : app_over_frame;
}

void app_over_leave(struct app_over *over) {
    over->inside = false;
    over->frame_held = false;
}
