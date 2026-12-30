#ifndef JUI_PLATFORM_LINUX_APP_OVER_H
#define JUI_PLATFORM_LINUX_APP_OVER_H

#include <stdbool.h>

enum app_over_place { app_over_frame = 0, app_over_page = 1, app_over_left = 2 };

struct app_over {
    bool held;
    bool frame_held;
    bool inside;
};

enum app_over_place app_over_step(struct app_over *over, bool content, bool left_button, bool pressed);
void app_over_leave(struct app_over *over);

#endif
