#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_name,
    slot_line,
    slot_router,
    router_catalog = 1,
    router_hash = 0x7007e,
    router_size = 40,
    heard_cap = 64
};

static JuiEngine engine;
static uint8_t heard[heard_cap];
static uint32_t heard_length;
static uint32_t heard_count;

static SdkSize router_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(router_size, router_size) : 0;
}

static void router_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
}

static uint32_t router_event(SdkNode node, uint32_t kind, uint32_t argument) {
    heard_length = 0;
    for (uint32_t byte = sdk_text_byte(node, sdk_ref_scratch, 0); kind == sdk_event_route && byte != sdk_byte_end && heard_length < heard_cap;
         byte = sdk_text_byte(node, sdk_ref_scratch, heard_length)) {
        heard[heard_length++] = (uint8_t)byte;
    }
    heard_count += kind == sdk_event_route ? 1 : 0;
    return argument == 0 ? 1 : 0;
}

static const SdkComponent components[] = {{0, router_measure, router_paint, router_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = router_hash, .component_count = 1, .components = components};

static void screen(void) {
    static const uint32_t children[] = {slot_name, slot_line, slot_router};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, router_catalog, "https://example.org/router.json", router_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 3);
    kit_component(&engine, slot_name, "name", "Text");
    kit_text(&engine, slot_name, "text", "rows.csv");
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "a,b\n");
    kit_typed(&engine, slot_router, router_catalog, 0);
    uint32_t registered = jui_engine_register(&engine, &package);
    (void)registered;
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    heard_count = 0;
}

static void a_save_stages_its_name_kind_and_bytes(ctest_t *test) {
    screen();
    uint32_t name = kit_node_of(&engine, slot_name);
    uint32_t line = kit_node_of(&engine, slot_line);
    CHECK_EQ_U64(test, sdk_save_write(line, jui_basic_text_text), 0);
    CHECK_EQ_U64(test, sdk_save_begin(name, jui_basic_text_text, sdk_mime_csv), 1);
    CHECK_EQ_U64(test, sdk_save_begin(name, jui_basic_text_text, sdk_mime_csv), 0);
    CHECK_EQ_U64(test, sdk_save_write(line, jui_basic_text_text), 4);
    CHECK_EQ_U64(test, sdk_save_write(line, jui_basic_text_text), 4);
    sdk_save_end();
    CHECK_EQ_U64(test, jui_engine_take_requests(&engine), jui_request_save);
    JuiSaveChunk chunk = jui_engine_save_take(&engine);
    CHECK_EQ_U64(test, chunk.flags, jui_save_begun | jui_save_ended);
    CHECK_EQ_U64(test, chunk.mime, sdk_mime_csv);
    CHECK(test, kit_text_is(chunk.name, "rows.csv"));
    CHECK(test, kit_text_is(chunk.bytes, "a,b\na,b\n"));
    CHECK_EQ_U64(test, jui_engine_save_take(&engine).bytes.length, 0);
    CHECK_EQ_U64(test, sdk_save_begin(name, jui_basic_text_text, sdk_mime_binary + 1), 0);
}

static void a_full_stage_refuses_until_the_host_drains_it(ctest_t *test) {
    screen();
    uint32_t line = kit_node_of(&engine, slot_line);
    CHECK_EQ_U64(test, sdk_save_begin(kit_node_of(&engine, slot_name), jui_basic_text_text, sdk_mime_text), 1);
    uint32_t written = 0;
    for (uint32_t step = sdk_save_write(line, jui_basic_text_text); step > 0; step = sdk_save_write(line, jui_basic_text_text)) {
        written += step;
    }
    CHECK_EQ_U64(test, written, jui_save_bytes);
    JuiSaveChunk first = jui_engine_save_take(&engine);
    CHECK_EQ_U64(test, first.flags, jui_save_begun);
    CHECK_EQ_U64(test, first.bytes.length, jui_save_bytes);
    CHECK_EQ_U64(test, sdk_save_write(line, jui_basic_text_text), 4);
    sdk_save_end();
    JuiSaveChunk last = jui_engine_save_take(&engine);
    CHECK_EQ_U64(test, last.flags, jui_save_ended);
    CHECK_EQ_U64(test, last.bytes.length, 4);
}

static void a_route_change_asks_the_host_and_the_way_back_reaches_its_node(ctest_t *test) {
    screen();
    uint32_t router = kit_node_of(&engine, slot_router);
    sdk_route_changed(router, sdk_ref_scratch, sdk_route_push);
    CHECK_EQ_U64(test, jui_engine_take_requests(&engine), jui_request_route);
    sdk_route_changed(kit_node_of(&engine, slot_name), jui_basic_text_text, sdk_route_replace);
    JuiRouteChange change = jui_engine_route_take(&engine);
    CHECK_EQ_U64(test, change.how, sdk_route_replace);
    CHECK(test, kit_text_is(change.text, "rows.csv"));
    sdk_route_changed(router, sdk_ref_scratch, sdk_route_push);
    CHECK_EQ_U64(test, kit_route(&engine, "orders"), jui_apply_ok);
    CHECK_EQ_U64(test, heard_count, 1);
    CHECK_EQ_U64(test, heard_length, 6);
    CHECK(test, memcmp(heard, "orders", 6) == 0);
}

static void a_route_back_asks_the_host_and_an_unknown_way_is_dropped(ctest_t *test) {
    screen();
    uint32_t router = kit_node_of(&engine, slot_router);
    sdk_route_changed(router, sdk_ref_scratch, sdk_route_back);
    CHECK_EQ_U64(test, jui_engine_take_requests(&engine), jui_request_route);
    CHECK_EQ_U64(test, jui_engine_route_take(&engine).how, sdk_route_back);
    sdk_route_changed(router, sdk_ref_scratch, sdk_route_back + 1);
    CHECK_EQ_U64(test, jui_engine_take_requests(&engine), 0);
}

static void a_route_with_no_owner_is_dropped(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, kit_route(&engine, "orders"), jui_apply_ok);
    CHECK_EQ_U64(test, heard_count, 0);
}

CTEST_SUITE("calls", {"a_save_stages_its_name_kind_and_bytes", a_save_stages_its_name_kind_and_bytes},
            {"a_full_stage_refuses_until_the_host_drains_it", a_full_stage_refuses_until_the_host_drains_it},
            {"a_route_change_asks_the_host_and_the_way_back_reaches_its_node", a_route_change_asks_the_host_and_the_way_back_reaches_its_node},
            {"a_route_back_asks_the_host_and_an_unknown_way_is_dropped", a_route_back_asks_the_host_and_an_unknown_way_is_dropped},
            {"a_route_with_no_owner_is_dropped", a_route_with_no_owner_is_dropped})
