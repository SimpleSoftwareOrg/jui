#include <stdio.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    item_total = 400,
    step_us = 16000,
    limit_us = 100000,
    stall_us = 1000000
};

static JuiEngine engine;
static uint64_t now;

static uint32_t offset_at(uint64_t time) {
    now = time;
    kit_tick(&engine, now);
    jui_engine_frame(&engine);
    return engine.frame.scrolls[0].offset;
}

static uint32_t flung(uint32_t scroll) {
    static char path[32];
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 200);
    kit_preferences(&engine, records_motion_full, scroll);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    for (uint32_t i = 0; i < item_total; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Item");
    }
    uint32_t from = offset_at(stall_us);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 150, now});
    kit_touch_at(&engine, records_pointer_move, (KitPlace){50, 110, now + step_us});
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 110, now + step_us});
    now += step_us;
    for (uint32_t i = 0; i < 4; i++) {
        from = offset_at(now + step_us);
    }
    return from;
}

static uint32_t at_rest(void) {
    uint32_t offset = 0;
    for (uint32_t i = 0; i < 1000 && jui_engine_gliding(&engine); i++) {
        offset = offset_at(now + step_us);
    }
    return offset;
}

static void a_stall_in_a_glide_is_no_jump(ctest_t *test) {
    static const uint32_t profiles[] = {records_scroll_ios, records_scroll_android};
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t before = flung(profiles[i]);
        uint32_t allowed = offset_at(now + limit_us) - before;
        uint32_t end = at_rest();
        CHECK(test, allowed > 0 && end > before + allowed);
        CHECK_EQ_U64(test, flung(profiles[i]), before);
        CHECK_EQ_U64(test, offset_at(now + stall_us) - before, allowed);
        CHECK(test, jui_engine_gliding(&engine));
        CHECK_EQ_U64(test, at_rest(), end);
    }
}

CTEST_SUITE("glide", { "a_stall_in_a_glide_is_no_jump", a_stall_in_a_glide_is_no_jump })
