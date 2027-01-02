#include <string.h>

#include "core/frame/identity.h"
#include "core/frame/names.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_icon,
    slot_label,
    slot_button
};

enum {
    media_root,
    media_video,
    media_audio,
    media_named_video,
    media_named_audio
};

enum {
    pair_root,
    pair_first,
    pair_second,
    pair_pick,
    pair_label
};

enum {
    desc_catalog = 1,
    desc_hash = 0x5eed0009,
    desc_slot = 0,
    desc_side = 10
};

static JuiEngine engine;
static uint32_t desc_evals_before;
static uint32_t desc_evals_after;
static bool desc_heading_kept;

static void put_media(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 1200);
    kit_component(&engine, media_video, "video", "Video");
    kit_text(&engine, media_video, "url", "https://example.org/clip.mp4");
    kit_component(&engine, media_audio, "audio", "AudioPlayer");
    kit_text(&engine, media_audio, "url", "https://example.org/song.ogg");
    kit_text(&engine, media_audio, "description", "Theme song");
    kit_component(&engine, media_named_video, "named_video", "Video");
    kit_text(&engine, media_named_video, "url", "https://example.org/night.mp4");
    kit_accessibility(&engine, media_named_video, "Opening night", "/none");
    kit_component(&engine, media_named_audio, "named_audio", "AudioPlayer");
    kit_text(&engine, media_named_audio, "url", "https://example.org/door.ogg");
    kit_accessibility(&engine, media_named_audio, "Door music", "/none");
    kit_component(&engine, media_root, "root", "Column");
    const uint32_t children[] = {media_video, media_audio, media_named_video, media_named_audio};
    kit_children(&engine, media_root, children, 4);
    jui_engine_frame(&engine);
}

static void put_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 200);
    kit_data_text(&engine, "/hint", "Closes the order");
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "X");
    kit_component(&engine, slot_button, "close", "Button");
    kit_child_at(&engine, slot_button, "child", slot_label);
    kit_accessibility(&engine, slot_button, "Close order", "/hint");
    kit_component(&engine, slot_icon, "icon", "Row");
    kit_accessibility(&engine, slot_icon, "Section end", "/none");
    kit_component(&engine, slot_root, "root", "Column");
    const uint32_t children[] = {slot_button, slot_icon};
    kit_children(&engine, slot_root, children, 2);
    jui_engine_frame(&engine);
}

static const JuiA11y *entry_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return &engine.frame.a11y[i];
        }
    }
    return 0;
}

static JuiBytes text_of(const JuiA11y *entry) {
    return jui_frame_name(&engine, entry->node, entry->text_offset, entry->text_length);
}

static void a_label_replaces_the_name(ctest_t *test) {
    put_screen();
    const JuiA11y *button = entry_of(slot_button);
    CHECK(test, button != 0);
    CHECK_EQ_U64(test, button->role, sdk_role_button);
    CHECK(test, kit_text_is(text_of(button), "Close order"));
    CHECK(test, (button->flags & sdk_a11y_live_polite) != 0);
}

static void a_label_names_a_silent_component(ctest_t *test) {
    put_screen();
    const JuiA11y *icon = entry_of(slot_icon);
    CHECK(test, icon != 0);
    CHECK_EQ_U64(test, icon->role, sdk_role_group);
    CHECK(test, kit_text_is(text_of(icon), "Section end"));
}

static void a_description_is_bound(ctest_t *test) {
    put_screen();
    uint32_t node = kit_node_of(&engine, slot_button);
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.description_count; i++) {
        const JuiDescription *description = &engine.frame.descriptions[i];
        JuiBytes text = {engine.frame.text + description->offset, description->length};
        found += description->node == node && kit_text_is(text, "Closes the order") ? 1 : 0;
    }
    CHECK_EQ_U64(test, found, 1);
}

static uint32_t icons_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        found += engine.frame.draws[i].kind == jui_draw_icon && engine.frame.draws[i].node == node ? 1 : 0;
    }
    return found;
}

static uint32_t targets_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        found += engine.frame.targets[i].node == node ? 1 : 0;
    }
    return found;
}

static uint32_t busy_flags(void) {
    const JuiA11y *entry = entry_of(slot_button);
    return entry != 0 ? entry->flags & (sdk_a11y_busy | sdk_a11y_disabled) : UINT32_MAX;
}

static void a_busy_button_is_marked_and_takes_no_press(ctest_t *test) {
    put_screen();
    CHECK_EQ_U64(test, busy_flags(), 0);
    CHECK_EQ_U64(test, icons_of(slot_button), 0);
    CHECK(test, targets_of(slot_button) > 0);
    kit_data_flag(&engine, "/busy", 1);
    kit_bound(&engine, slot_button, "juiBusy", "/busy");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, busy_flags(), sdk_a11y_busy | sdk_a11y_disabled);
    CHECK_EQ_U64(test, icons_of(slot_button), 1);
    CHECK_EQ_U64(test, targets_of(slot_button), 0);
    kit_data_flag(&engine, "/busy", 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, busy_flags(), 0);
    CHECK_EQ_U64(test, icons_of(slot_button), 0);
    CHECK(test, targets_of(slot_button) > 0);
}

static void a_tone_and_a_weight_say_nothing(ctest_t *test) {
    static JuiA11y plain[8];
    put_screen();
    uint32_t count = engine.frame.a11y_count;
    CHECK(test, count > 1 && count <= sizeof plain / sizeof plain[0]);
    if (count > sizeof plain / sizeof plain[0]) {
        return;
    }
    memcpy(plain, engine.frame.a11y, count * sizeof plain[0]);
    uint64_t drawn = engine.frame.digest;
    kit_text(&engine, slot_label, "juiTone", "warning");
    kit_number(&engine, slot_label, "juiStrong", 1);
    kit_text(&engine, slot_button, "juiTone", "error");
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.digest != drawn);
    CHECK_EQ_U64(test, engine.frame.a11y_count, count);
    for (uint32_t i = 0; i < count; i++) {
        const JuiA11y *entry = &engine.frame.a11y[i];
        CHECK_EQ_U64(test, entry->role, plain[i].role);
        CHECK_EQ_U64(test, entry->flags, plain[i].flags);
        CHECK_EQ_U64(test, entry->text_length, plain[i].text_length);
    }
    CHECK(test, kit_text_is(text_of(entry_of(slot_button)), "Close order"));
}

static void media_keeps_not_playable_after_a_label(ctest_t *test) {
    put_media();
    const JuiA11y *video = entry_of(media_named_video);
    const JuiA11y *audio = entry_of(media_named_audio);
    CHECK(test, video != 0 && audio != 0);
    if (video == 0 || audio == 0) {
        return;
    }
    CHECK(test, kit_text_is(text_of(video), "Opening night, Video: not playable here"));
    CHECK(test, kit_text_is(text_of(audio), "Door music, AudioPlayer: not playable here"));
}

static void media_without_a_label_is_named_by_its_caption(ctest_t *test) {
    put_media();
    const JuiA11y *video = entry_of(media_video);
    const JuiA11y *audio = entry_of(media_audio);
    CHECK(test, video != 0 && audio != 0);
    if (video == 0 || audio == 0) {
        return;
    }
    CHECK(test, kit_text_is(text_of(video), "Video: not playable here"));
    CHECK(test, kit_text_is(text_of(audio), "Theme song: not playable here"));
}

static void put_pair(void) {
    static const uint32_t children[] = {pair_first, pair_second};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 300, 200);
    kit_data_length(&engine, "/open", 2);
    kit_data_length(&engine, "/paid", 2);
    kit_component(&engine, pair_first, "first", "Column");
    kit_template(&engine, pair_first, pair_pick, "/open");
    kit_component(&engine, pair_second, "second", "Column");
    kit_template(&engine, pair_second, pair_pick, "/paid");
    kit_component(&engine, pair_pick, "pick", "Button");
    kit_child_at(&engine, pair_pick, "child", pair_label);
    kit_action(&engine, pair_pick, "pick", "/open");
    kit_component(&engine, pair_label, "label", "Text");
    kit_text(&engine, pair_label, "text", "Pick");
    kit_component(&engine, pair_root, "root", "Column");
    kit_children(&engine, pair_root, children, 2);
    jui_engine_frame(&engine);
}

static uint32_t twins(void) {
    const JuiFrame *frame = &engine.frame;
    uint32_t found = 0;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        for (uint32_t other = node + 1; other < frame->nodes; other++) {
            found += jui_frame_identity(frame, node) == jui_frame_identity(frame, other) ? 1 : 0;
        }
    }
    return found;
}

static bool sends(uint32_t target) {
    jui_engine_outbox_clear(&engine);
    kit_a11y(&engine, jui_frame_identity(&engine.frame, engine.frame.targets[target].node), records_a11y_activate);
    jui_engine_frame(&engine);
    return jui_engine_outbox(&engine).length > 0;
}

static bool sends_itself(uint32_t target) {
    uint32_t item = engine.frame.item[engine.frame.targets[target].node];
    return sends(target) && engine.focus.item == item;
}

static void lists_that_share_a_template_have_no_twins(ctest_t *test) {
    put_pair();
    CHECK_EQ_U64(test, engine.frame.target_count, 4);
    CHECK_EQ_U64(test, twins(), 0);
    for (uint32_t target = 0; target < engine.frame.target_count; target++) {
        CHECK(test, sends_itself(target));
    }
}

static void show_first(uint32_t times) {
    static const uint32_t children[] = {pair_pick, pair_pick};
    kit_children(&engine, pair_root, children, times);
    jui_engine_frame(&engine);
}

static void an_identity_two_nodes_share_is_refused(ctest_t *test) {
    put_pair();
    show_first(2);
    CHECK_EQ_U64(test, engine.frame.target_count, 2);
    CHECK(test, twins() > 0);
    CHECK(test, !sends(0));
    CHECK(test, !sends(1));
    CHECK(test, engine.focus.row == jui_row_none);
    show_first(1);
    CHECK_EQ_U64(test, twins(), 0);
    CHECK(test, sends(0));
}

static void an_identity_that_is_gone_does_nothing(ctest_t *test) {
    enum { gone = 77 };
    put_pair();
    CHECK(test, sends_itself(0));
    uint32_t item = engine.focus.item;
    jui_engine_outbox_clear(&engine);
    CHECK_EQ_U64(test, kit_a11y(&engine, gone, records_a11y_activate), jui_apply_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    CHECK_EQ_U64(test, engine.focus.item, item);
}

static SdkSize desc_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(desc_side, desc_side) : 0;
}

static void desc_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)point;
    (void)size;
    for (uint32_t i = 0; i < jui_description_cap; i++) {
        sdk_a11y_description(node, desc_slot);
    }
    desc_evals_before = engine.frame.text_evals;
    engine.frame.heading.kept = true;
    sdk_a11y_description(node, desc_slot);
    desc_evals_after = engine.frame.text_evals;
    desc_heading_kept = engine.frame.heading.kept;
    sdk_a11y(node, sdk_role_textbox, sdk_slot_count);
}

static void put_descriptions(void) {
    static const SdkComponent components[] = {{0, desc_measure, desc_paint, 0, 0}};
    static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = desc_hash, .component_count = 1, .components = components};
    static const uint32_t children[] = {slot_button};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 200);
    kit_catalog(&engine, desc_catalog, "https://example.org/desc.json", desc_hash);
    kit_data_text(&engine, "/note", "x");
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_typed(&engine, slot_button, desc_catalog, 0);
    kit_slot_bound(&engine, slot_button, desc_slot, "/note");
    (void)jui_engine_register(&engine, &package);
    desc_evals_before = 0;
    desc_evals_after = 0;
    desc_heading_kept = false;
    jui_engine_frame(&engine);
}

static void a_description_past_the_cap_skips_text_eval(ctest_t *test) {
    put_descriptions();
    const JuiA11y *entry = entry_of(slot_button);
    CHECK_EQ_U64(test, engine.frame.description_count, jui_description_cap);
    CHECK(test, desc_evals_before >= jui_description_cap);
    CHECK_EQ_U64(test, desc_evals_after, desc_evals_before);
    CHECK(test, desc_heading_kept);
    CHECK(test, (engine.frame.losses & (1u << jui_limit_descriptions)) != 0);
    CHECK_EQ_U64(test, engine.frame.refused, 1);
    CHECK(test, entry != 0 && (entry->flags & sdk_a11y_shortened) != 0);
}

CTEST_SUITE("accessibility",
            { "a_label_replaces_the_name", a_label_replaces_the_name },
            { "a_label_names_a_silent_component", a_label_names_a_silent_component },
            { "a_description_is_bound", a_description_is_bound },
            { "a_busy_button_is_marked_and_takes_no_press", a_busy_button_is_marked_and_takes_no_press },
            { "a_tone_and_a_weight_say_nothing", a_tone_and_a_weight_say_nothing },
            { "media_keeps_not_playable_after_a_label", media_keeps_not_playable_after_a_label },
            { "media_without_a_label_is_named_by_its_caption", media_without_a_label_is_named_by_its_caption },
            { "lists_that_share_a_template_have_no_twins", lists_that_share_a_template_have_no_twins },
            { "an_identity_two_nodes_share_is_refused", an_identity_two_nodes_share_is_refused },
            { "an_identity_that_is_gone_does_nothing", an_identity_that_is_gone_does_nothing },
            { "a_description_past_the_cap_skips_text_eval", a_description_past_the_cap_skips_text_eval })
