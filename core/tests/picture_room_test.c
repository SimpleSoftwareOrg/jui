#include "ctest/ctest.h"
#include "core/core.h"

#include <string.h>

#include "core/draw/draw.h"
#include "core/sdk/sdk.h"
#include "platform/web/host/host.h"
#include "records/records.h"
#include "render/render.h"

enum {
    filler_count = 9,
    filler_bytes = 8000,
    filler_per_batch = 3,
    page_width = 5000,
    page_height = 600,
    clamped_width = 4095,
    small_width = 80,
    url_fit_shift = 17,
    url_box_shift = 20,
    slot_root = 0,
    slot_cover = 1,
    slot_small = 2,
    slot_first = 3,
    slot_filler_first = 4,
    child_count = filler_count + 3
};

typedef struct {
    const char *url;
    uint32_t fit;
    uint32_t width;
    bool found;
    uint32_t address;
    uint32_t number;
    bool drawn;
} SeenPicture;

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
    static const uint32_t child_slots[child_count] = {slot_cover, slot_small, slot_first, 4, 5, 6, 7, 8, 9, 10, 11, 12};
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

static uint32_t send_first(void) {
    static const uint8_t first_url[] = "first.png";
    static const uint8_t contain_fit[] = "contain";
    static const uint8_t small_variant[] = "smallFeature";
    open_inbox();
    put_component(slot_first, "first", "Image");
    put_string(slot_first, "url", first_url, sizeof first_url - 1);
    put_string(slot_first, "fit", contain_fit, sizeof contain_fit - 1);
    put_string(slot_first, "variant", small_variant, sizeof small_variant - 1);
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

static uintptr_t pointer_of(uint32_t low) {
    uintptr_t high = 0;
    uint8_t *inbox = jui_core_inbox();
    memcpy(&high, &inbox, sizeof high);
    return (high & ~(uintptr_t)UINT32_MAX) | low;
}

static bool url_matches(uint32_t low, const char *wanted, uint32_t length) {
    const char *url = NULL;
    uintptr_t address = pointer_of(low);
    memcpy(&url, &address, sizeof url);
    return low != 0 && memcmp(url, wanted, length) == 0;
}

static void match_picture(const uint32_t *command, SeenPicture *target) {
    uint32_t length = (uint32_t)strlen(target->url);
    uint32_t expected = length | target->fit << url_fit_shift | target->width << url_box_shift;
    if (command[0] == host_op_picture && command[2] == expected && url_matches(command[1], target->url, length)) {
        target->found = true;
        target->address = command[1];
        target->number = command[3];
    }
}

static void match_draw(const uint32_t *command, SeenPicture *pictures, uint32_t picture_count) {
    if (command[0] != host_op_draw || command[1] == 0) {
        return;
    }
    const struct render_instance *items = NULL;
    uintptr_t address = pointer_of(command[1]);
    memcpy(&items, &address, sizeof items);
    for (uint32_t i = 0; i < command[2]; i++) {
        if (items[i].params[render_param_kind] != (float)render_kind_image) {
            continue;
        }
        for (uint32_t entry = 0; entry < picture_count; entry++) {
            pictures[entry].drawn = pictures[entry].drawn || items[i].params[render_param_picture] == (float)pictures[entry].number;
        }
    }
}

static void run_frames(SeenPicture *pictures, uint32_t picture_count, bool check_draws) {
    for (uint32_t round = 0; round < 64; round++) {
        uint32_t answer = jui_web_frame();
        const uint32_t *commands = host_commands();
        uint32_t count = jui_web_commands_take();
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t *command = commands + i * host_command_words;
            for (uint32_t entry = 0; entry < picture_count && !check_draws; entry++) {
                match_picture(command, &pictures[entry]);
            }
            if (check_draws) {
                match_draw(command, pictures, picture_count);
            }
        }
        if (answer == 0) {
            break;
        }
    }
}

static void check_picture_requests(ctest_t *test) {
    SeenPicture pictures[3] = {
        {"first.png", sdk_fit_contain, small_width, false, 0, 0, false},
        {"above.png", sdk_fit_cover, clamped_width, false, 0, 0, false},
        {"small.png", sdk_fit_contain, small_width, false, 0, 0, false},
    };
    run_frames(pictures, 3, false);
    CHECK(test, pictures[0].found);
    CHECK(test, pictures[1].found);
    CHECK(test, pictures[2].found);
    CHECK(test, pictures[1].address > pictures[0].address);
    CHECK(test, pictures[1].address - pictures[0].address > UINT16_MAX);
    CHECK(test, pictures[2].address > pictures[0].address);
    CHECK(test, pictures[2].address - pictures[0].address > UINT16_MAX);
    CHECK_EQ_U64(test, jui_web_image_ready(pictures[1].number, jui_draw_image_loaded), 1);
    CHECK_EQ_U64(test, jui_web_image_ready(pictures[2].number, jui_draw_image_loaded), 1);
    run_frames(pictures + 1, 2, true);
    CHECK(test, pictures[1].drawn);
    CHECK(test, pictures[2].drawn);
}

static void picture_above_64k_packs_fit_and_width(ctest_t *test) {
    CHECK_EQ_U64(test, begin_page() >> jui_core_refused_bit, 0);
    CHECK_EQ_U64(test, send_first() >> jui_core_refused_bit, 0);
    for (uint32_t batch = 0; batch < filler_count; batch += filler_per_batch) {
        CHECK_EQ_U64(test, send_fillers(batch) >> jui_core_refused_bit, 0);
    }
    CHECK_EQ_U64(test, send_images() >> jui_core_refused_bit, 0);
    check_picture_requests(test);
}

CTEST_SUITE("picture_room",
            { "picture_above_64k_packs_fit_and_width", picture_above_64k_packs_fit_and_width })
