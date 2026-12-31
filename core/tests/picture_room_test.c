#include "ctest/ctest.h"
#include "core/core.h"

#include <string.h>

#include "core/sdk/sdk.h"
#include "platform/web/host/host.h"
#include "records/records.h"

enum {
    filler_count = 9,
    filler_bytes = 8000,
    filler_per_batch = 3,
    page_width = 5000,
    page_height = 300,
    clamped_width = 4095,
    small_width = 80,
    url_fit_shift = 17,
    url_box_shift = 20,
    slot_root = 0,
    slot_cover = 1,
    slot_small = 2,
    slot_filler_first = 3,
    child_count = filler_count + 2
};

static RecordsWriter writer;
static uint32_t used;
static uint8_t filler[filler_bytes];

static void *start(uint32_t kind) {
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

static void end(void) {
    used = records_writer_finish(&writer) > 0 ? writer.used : 0;
}

static void open_inbox(void) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
}

static void put_component(uint32_t slot, const char *name, const char *type) {
    RecordsComponent *component = start(records_kind_component);
    component->component = slot;
    component->type = RECORDS_NONE;
    component->component_id = text(name);
    component->type_name = text(type);
    end();
}

static void put_string(uint32_t slot, const char *key, const uint8_t *value, uint32_t length) {
    RecordsProperty *property = start(records_kind_property);
    property->component = slot;
    property->key = RECORDS_NONE;
    property->value = records_value_string;
    property->key_name = text(key);
    property->text = records_writer_tail(&writer, value, length);
    end();
}

static uint32_t begin_page(void) {
    static const uint32_t child_slots[child_count] = {slot_cover, slot_small, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    jui_web_start();
    open_inbox();
    RecordsViewport *viewport = start(records_kind_viewport);
    viewport->width = page_width;
    viewport->height = page_height;
    viewport->scale = 1024;
    end();
    RecordsCatalog *catalog = start(records_kind_catalog);
    catalog->catalog_id = text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    end();
    RecordsSurfaceCreate *surface = start(records_kind_surface_create);
    surface->surface_id = text("main");
    end();
    static const uint8_t start_align[] = "start";
    put_component(slot_root, "root", "Column");
    put_string(slot_root, "align", start_align, sizeof start_align - 1);
    RecordsChildren *children = start(records_kind_children);
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = child_count;
    children->key_name = text("children");
    children->list = records_writer_tail(&writer, child_slots, sizeof child_slots);
    end();
    return jui_web_accept(used);
}

static uint32_t send_fillers(uint32_t first) {
    memset(filler, 'a', sizeof filler);
    open_inbox();
    for (uint32_t i = 0; i < filler_per_batch; i++) {
        put_component(slot_filler_first + first + i, "fill", "Text");
        put_string(slot_filler_first + first + i, "text", filler, sizeof filler);
    }
    return jui_web_accept(used);
}

static uint32_t send_images(void) {
    static const uint8_t cover_url[] = "above.png";
    static const uint8_t small_url[] = "small.png";
    static const uint8_t cover_fit[] = "cover";
    static const uint8_t contain_fit[] = "contain";
    static const uint8_t small_variant[] = "smallFeature";
    open_inbox();
    put_component(slot_cover, "pic", "Image");
    put_string(slot_cover, "url", cover_url, sizeof cover_url - 1);
    put_string(slot_cover, "fit", cover_fit, sizeof cover_fit - 1);
    put_component(slot_small, "mini", "Image");
    put_string(slot_small, "url", small_url, sizeof small_url - 1);
    put_string(slot_small, "fit", contain_fit, sizeof contain_fit - 1);
    put_string(slot_small, "variant", small_variant, sizeof small_variant - 1);
    return jui_web_accept(used);
}

static bool seen_command(const uint32_t *command, const char *wanted, uint32_t fit, uint32_t width) {
    uint32_t length = (uint32_t)strlen(wanted);
    uint32_t expected = length | fit << url_fit_shift | width << url_box_shift;
    return command[0] == host_op_picture && command[1] != 0 && command[2] == expected;
}

static void check_picture_requests(ctest_t *test) {
    bool found_cover = false;
    bool found_small = false;
    uint32_t draws = 0;
    for (uint32_t round = 0; round < 64; round++) {
        uint32_t answer = jui_web_frame();
        const uint32_t *commands = host_commands();
        uint32_t count = jui_web_commands_take();
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t *command = commands + i * host_command_words;
            draws += command[0] == host_op_draw ? 1 : 0;
            found_cover = found_cover || seen_command(command, "above.png", sdk_fit_cover, clamped_width);
            found_small = found_small || seen_command(command, "small.png", sdk_fit_contain, small_width);
        }
        if (answer == 0) {
            break;
        }
    }
    CHECK(test, draws >= 1);
    CHECK(test, found_cover);
    CHECK(test, found_small);
}

static void picture_above_64k_packs_fit_and_width(ctest_t *test) {
    CHECK_EQ_U64(test, begin_page() >> jui_core_refused_bit, 0);
    for (uint32_t batch = 0; batch < filler_count; batch += filler_per_batch) {
        CHECK_EQ_U64(test, send_fillers(batch) >> jui_core_refused_bit, 0);
    }
    CHECK_EQ_U64(test, send_images() >> jui_core_refused_bit, 0);
    check_picture_requests(test);
}

CTEST_SUITE("picture_room",
            { "picture_above_64k_packs_fit_and_width", picture_above_64k_packs_fit_and_width })
