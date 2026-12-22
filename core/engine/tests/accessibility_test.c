#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_icon,
    slot_label,
    slot_button,
    slot_save,
    slot_save_text,
    slot_note,
    slot_long,
    slot_modal = slot_long + 3,
    slot_opener,
    slot_closed,
    slot_closed_text
};

enum { long_texts = 3, long_bytes = 1800, alphabet = 20 };

enum {
    media_root,
    media_video,
    media_audio,
    media_named_video,
    media_named_audio
};

static JuiEngine engine;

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
    JuiBytes text = {engine.frame.text + entry->text_offset, entry->text_length};
    return text;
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

static void a_button_is_named_by_its_content(ctest_t *test) {
    put_screen();
    kit_component(&engine, slot_save_text, "save_text", "Text");
    kit_text(&engine, slot_save_text, "text", "Save Changes");
    kit_component(&engine, slot_save, "save", "Button");
    kit_child_at(&engine, slot_save, "child", slot_save_text);
    kit_action(&engine, slot_save, "save", "");
    kit_component(&engine, slot_note, "note", "Text");
    kit_text(&engine, slot_note, "text", "Synced");
    const uint32_t children[] = {slot_save, slot_button, slot_icon, slot_note};
    kit_children(&engine, slot_root, children, 4);
    jui_engine_frame(&engine);
    const JuiA11y *save = entry_of(slot_save);
    CHECK(test, save != 0);
    CHECK_EQ_U64(test, save->role, sdk_role_button);
    CHECK(test, kit_text_is(text_of(save), "Save Changes"));
    CHECK(test, kit_text_is(text_of(entry_of(slot_button)), "Close order"));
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

/* The content of a closed Modal is hidden: a Text of its own, or one under a hidden Column. */
static void put_button_with_closed_modal(bool wrapped) {
    put_screen();
    kit_component(&engine, slot_opener, "opener", "Text");
    kit_text(&engine, slot_opener, "text", "Open");
    kit_component(&engine, slot_closed_text, "closed_text", "Text");
    kit_text(&engine, slot_closed_text, "text", "Hidden words");
    if (wrapped) {
        kit_component(&engine, slot_closed, "closed", "Column");
        const uint32_t lines[] = {slot_closed_text};
        kit_children(&engine, slot_closed, lines, 1);
    }
    kit_component(&engine, slot_modal, "modal", "Modal");
    kit_child_at(&engine, slot_modal, "trigger", slot_opener);
    kit_child_at(&engine, slot_modal, "content", wrapped ? slot_closed : slot_closed_text);
    kit_component(&engine, slot_save, "save", "Button");
    kit_child_at(&engine, slot_save, "child", slot_modal);
    kit_action(&engine, slot_save, "save", "");
    const uint32_t children[] = {slot_save};
    kit_children(&engine, slot_root, children, 1);
    jui_engine_frame(&engine);
}

static void a_hidden_part_gives_no_words_to_a_name(ctest_t *test) {
    put_button_with_closed_modal(false);
    CHECK(test, jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_closed_text)));
    CHECK(test, kit_text_is(text_of(entry_of(slot_save)), "Open"));
}

static void a_part_under_a_hidden_parent_gives_no_words_to_a_name(ctest_t *test) {
    put_button_with_closed_modal(true);
    CHECK(test, jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_closed_text)));
    CHECK(test, kit_text_is(text_of(entry_of(slot_save)), "Open"));
}

static void a_name_that_does_not_fit_is_marked_shortened(ctest_t *test) {
    static char text[long_bytes + 1];
    for (uint32_t i = 0; i < long_bytes; i++) {
        text[i] = "abcdefghij klmnopqrs"[i % alphabet];
    }
    put_screen();
    kit_data_text(&engine, "/long", text);
    for (uint32_t i = 0; i < long_texts; i++) {
        kit_component(&engine, slot_long + i, i == 0 ? "first" : i == 1 ? "second" : "third", "Text");
        kit_bound(&engine, slot_long + i, "text", "/long");
    }
    const uint32_t lines[] = {slot_long, slot_long + 1, slot_long + 2};
    kit_component(&engine, slot_save_text, "column", "Column");
    kit_children(&engine, slot_save_text, lines, long_texts);
    kit_component(&engine, slot_save, "save", "Button");
    kit_child_at(&engine, slot_save, "child", slot_save_text);
    kit_action(&engine, slot_save, "save", "");
    const uint32_t children[] = {slot_save};
    kit_children(&engine, slot_root, children, 1);
    jui_engine_frame(&engine);
    const JuiA11y *save = entry_of(slot_save);
    CHECK(test, save != 0);
    CHECK(test, save->text_length >= long_bytes && save->text_length < long_texts * long_bytes);
    CHECK(test, (save->flags & sdk_a11y_shortened) != 0);
}

CTEST_SUITE("accessibility",
            { "a_label_replaces_the_name", a_label_replaces_the_name },
            { "a_label_names_a_silent_component", a_label_names_a_silent_component },
            { "a_description_is_bound", a_description_is_bound },
            { "a_busy_button_is_marked_and_takes_no_press", a_busy_button_is_marked_and_takes_no_press },
            { "media_keeps_not_playable_after_a_label", media_keeps_not_playable_after_a_label },
            { "media_without_a_label_is_named_by_its_caption", media_without_a_label_is_named_by_its_caption },
            { "a_button_is_named_by_its_content", a_button_is_named_by_its_content },
            { "a_hidden_part_gives_no_words_to_a_name", a_hidden_part_gives_no_words_to_a_name },
            { "a_part_under_a_hidden_parent_gives_no_words_to_a_name", a_part_under_a_hidden_parent_gives_no_words_to_a_name },
            { "a_name_that_does_not_fit_is_marked_shortened", a_name_that_does_not_fit_is_marked_shortened })
