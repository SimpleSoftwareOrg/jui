#include <string.h>

#include "core/frame/motion.h"
#include "core/host/host.h"
#include "pass.h"
#include "theme/theme_axes.h"
#include "tools/looks/contrast.h"

enum {
    slot_count = 256,
    slot_probes = 8,
    disabled_cap = 64,
    least_pixels = 16,
    ink_least = 2,
    ground_share = 40,
    hundred = 100,
    half = 2,
    style_share = 1000,
    ratio_most = 999,
    hash_shift = 24,
    red_shift = 16,
    green_shift = 8,
    channel_mask = 255,
    ant_light_primary_525 = 0x1677ff,
    ant_light_primary_hover_525 = 0x4096ff,
    ant_dark_primary_525 = 0x1668dc,
    ant_dark_primary_hover_525 = 0x3c89e8,
    ant_white_525 = 0xffffff
};

typedef struct {
    uint32_t colour;
    uint32_t count;
} Slot;

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t right;
    uint32_t bottom;
} Box;

typedef struct {
    uint32_t nodes[disabled_cap];
    uint32_t count;
} Disabled;

static const uint32_t hash_factor = 2654435761u;
static const uint64_t mix_prime = 1099511628211u;
static const uint64_t mix_basis = 14695981039346656037u;
static const double ink_step = 8.0;
static const double exact_step_525 = 1.0;
static Slot slots[slot_count];

static uint32_t device_of(uint32_t pixels, uint32_t scale) {
    return pixels / jui_scale_unit * scale + pixels % jui_scale_unit * scale / jui_scale_unit;
}

static uint32_t least_of(uint32_t one, uint32_t other) {
    return one < other ? one : other;
}

static uint32_t most_of(uint32_t one, uint32_t other) {
    return one > other ? one : other;
}

static JuiRect common(JuiRect one, JuiRect other) {
    uint32_t left = most_of(sdk_left(one.point), sdk_left(other.point));
    uint32_t top = most_of(sdk_top(one.point), sdk_top(other.point));
    uint32_t right = least_of(sdk_left(one.point) + sdk_width(one.size), sdk_left(other.point) + sdk_width(other.size));
    uint32_t bottom = least_of(sdk_top(one.point) + sdk_height(one.size), sdk_top(other.point) + sdk_height(other.size));
    JuiRect rect = {sdk_point(left, top), sdk_size(right > left ? right - left : 0, bottom > top ? bottom - top : 0)};
    return rect;
}

static JuiRect shown_of(const JuiFrame *frame, const JuiDraw *draw) {
    JuiRect rect = {draw->point, draw->size};
    JuiRect shown = pass_shown(frame, draw->node, rect);
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        shown = pass_moves(frame, scroll, draw->node) ? common(shown, pass_outer(frame, scroll->node, scroll->rect)) : shown;
    }
    return shown;
}

static bool box_of(const InvariantRaster *raster, JuiRect shown, Box *box) {
    box->left = device_of(sdk_left(shown.point), raster->scale);
    box->top = device_of(sdk_top(shown.point), raster->scale);
    box->right = least_of(device_of(sdk_left(shown.point) + sdk_width(shown.size), raster->scale), raster->width);
    box->bottom = least_of(device_of(sdk_top(shown.point) + sdk_height(shown.size), raster->scale), raster->height);
    bool some = box->right > box->left && box->bottom > box->top;
    return some && (box->right - box->left) * (box->bottom - box->top) >= least_pixels;
}

static uint32_t colour_at(const InvariantRaster *raster, uint32_t column, uint32_t row) {
    const uint8_t *pixel = raster->pixels + ((size_t)(row - raster->first) * raster->width + column) * raster->pixel_bytes;
    return (uint32_t)pixel[0] << red_shift | (uint32_t)pixel[1] << green_shift | pixel[2];
}

static void count_colour(uint32_t colour) {
    uint32_t start = (colour * hash_factor) >> hash_shift;
    for (uint32_t probe = 0; probe < slot_probes; probe++) {
        Slot *slot = &slots[(start + probe) % slot_count];
        if (slot->count == 0 || slot->colour == colour) {
            slot->colour = colour;
            slot->count++;
            return;
        }
    }
}

static LooksShade shade_of(uint32_t colour) {
    LooksShade shade = {(double)(colour >> red_shift & channel_mask), (double)(colour >> green_shift & channel_mask),
                        (double)(colour & channel_mask)};
    return shade;
}

static double distance_of(double one, double other) {
    return one > other ? one - other : other - one;
}

static bool near(LooksShade one, uint32_t colour) {
    LooksShade other = shade_of(colour);
    return distance_of(one.red, other.red) <= ink_step && distance_of(one.green, other.green) <= ink_step &&
           distance_of(one.blue, other.blue) <= ink_step;
}

static uint32_t ground_of(const InvariantRaster *raster, const Box *box, struct render_colour ink, bool *clear) {
    memset(slots, 0, sizeof slots);
    for (uint32_t row = box->top; row < box->bottom; row++) {
        for (uint32_t column = box->left; column < box->right; column++) {
            count_colour(colour_at(raster, column, row));
        }
    }
    uint32_t first = 0;
    uint32_t second = 0;
    for (uint32_t i = 1; i < slot_count; i++) {
        if (slots[i].count > slots[first].count) {
            second = first;
            first = i;
        } else if (slots[i].count > slots[second].count || second == first) {
            second = i;
        }
    }
    bool inked = near(looks_over(ink, shade_of(slots[first].colour)), slots[first].colour) && ink.alpha > 0;
    const Slot *chosen = inked && slots[second].count > 0 ? &slots[second] : &slots[first];
    uint32_t area = (box->right - box->left) * (box->bottom - box->top);
    *clear = chosen->count * hundred >= area * ground_share;
    return chosen->colour;
}

static uint32_t inked_pixels(const InvariantRaster *raster, const Box *box, LooksShade ink) {
    uint32_t count = 0;
    for (uint32_t row = box->top; row < box->bottom && count < ink_least; row++) {
        for (uint32_t column = box->left; column < box->right && count < ink_least; column++) {
            count += near(ink, colour_at(raster, column, row)) ? 1 : 0;
        }
    }
    return count;
}

static void keep_disabled(Disabled *disabled, uint32_t node) {
    if (disabled->count < disabled_cap) {
        disabled->nodes[disabled->count++] = node;
    }
}

static void find_disabled(const JuiFrame *frame, Disabled *disabled) {
    disabled->count = 0;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        if ((pass_variant(&frame->draws[i]) & sdk_variant_disabled) != 0) {
            keep_disabled(disabled, frame->draws[i].node);
        }
    }
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if ((frame->a11y[i].flags & sdk_a11y_disabled) != 0) {
            keep_disabled(disabled, frame->a11y[i].node);
        }
    }
}

static bool exempt(const JuiFrame *frame, const Disabled *disabled, uint32_t node) {
    for (uint32_t i = 0; i < disabled->count; i++) {
        if (disabled->nodes[i] == node || pass_encloses(frame, disabled->nodes[i], node)) {
            return true;
        }
    }
    return false;
}

static bool holds_centre(JuiRect outer, JuiRect inner) {
    uint32_t across = sdk_left(inner.point) + sdk_width(inner.size) / half;
    uint32_t down = sdk_top(inner.point) + sdk_height(inner.size) / half;
    bool inside_across = across >= sdk_left(outer.point) && across < sdk_left(outer.point) + sdk_width(outer.size);
    return inside_across && down >= sdk_top(outer.point) && down < sdk_top(outer.point) + sdk_height(outer.size);
}

static bool covered(const JuiFrame *frame, uint32_t index, JuiRect shown) {
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool solid = draw->kind != jui_draw_text && draw->kind != jui_draw_icon && pass_node(frame, draw->node);
        bool under_image = i < index && draw->kind == jui_draw_image && pass_node(frame, draw->node) &&
                           pass_meets(shown_of(frame, draw), shown);
        bool over = i > index && solid && holds_centre(shown_of(frame, draw), shown);
        if (under_image || over || (i > index && draw->kind == jui_draw_scrim && draw->style < jui_motion_full)) {
            return true;
        }
    }
    return false;
}

static bool within_rgb(uint32_t colour, uint32_t expected, double step) {
    LooksShade one = shade_of(colour);
    LooksShade other = shade_of(expected);
    return distance_of(one.red, other.red) <= step && distance_of(one.green, other.green) <= step &&
           distance_of(one.blue, other.blue) <= step;
}

static bool listed_rgb_525(uint32_t colour, const uint32_t *values, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (within_rgb(colour, values[i], exact_step_525)) {
            return true;
        }
    }
    return false;
}

static bool ink_is_525(struct render_colour ink, uint32_t expected) {
    uint32_t rgb = (uint32_t)ink.red << red_shift | (uint32_t)ink.green << green_shift | ink.blue;
    return ink.alpha == channel_mask && rgb == expected;
}

static bool link_ground_525(bool light, uint32_t ground) {
    static const uint32_t light_grounds[] = {0xf5f5f5, 0xffffff};
    static const uint32_t dark_grounds[] = {0x000000, 0x141414, 0x1f1f1f, 0x262626, 0x313131};
    return light ? listed_rgb_525(ground, light_grounds, sizeof light_grounds / sizeof light_grounds[0])
                 : listed_rgb_525(ground, dark_grounds, sizeof dark_grounds / sizeof dark_grounds[0]);
}

static bool primary_ground_525(bool light, uint32_t ground) {
    static const uint32_t light_grounds[] = {ant_light_primary_525, ant_light_primary_hover_525};
    static const uint32_t dark_grounds[] = {ant_dark_primary_hover_525};
    return light ? listed_rgb_525(ground, light_grounds, sizeof light_grounds / sizeof light_grounds[0])
                 : listed_rgb_525(ground, dark_grounds, sizeof dark_grounds / sizeof dark_grounds[0]);
}

static bool excused_525(uint32_t style, struct render_colour ink, uint32_t ground) {
    JuiHostTheme theme = jui_host_theme_state();
    if (theme.theme != JUI_THEME_ID_ANT || theme.high_contrast != 0) {
        return false;
    }
    bool light = theme.mode == JUI_THEME_MODE_LIGHT;
    uint32_t tone = (style & sdk_text_tones) >> sdk_text_tone_shift;
    uint32_t words = style & (sdk_text_masked - 1);
    if (words == sdk_style_inverse && tone == sdk_tone_plain) {
        return ink_is_525(ink, ant_white_525) && primary_ground_525(light, ground);
    }
    uint32_t link = light ? ant_light_primary_525 : ant_dark_primary_525;
    bool links = tone == sdk_tone_accent || (words == sdk_style_link && tone == sdk_tone_plain);
    return links && ink_is_525(ink, link) && link_ground_525(light, ground);
}

static uint32_t judge(const Pass *pass, const InvariantRaster *raster, uint32_t index) {
    const JuiDraw *draw = &pass->frame->draws[index];
    uint32_t style = draw->style & sdk_pack_mask;
    JuiRect shown = shown_of(pass->frame, draw);
    Box box;
    if (!box_of(raster, shown, &box) || covered(pass->frame, index, shown)) {
        return UINT32_MAX;
    }
    struct render_colour ink = looks_ink(style);
    bool clear = false;
    uint32_t ground_colour = ground_of(raster, &box, ink, &clear);
    LooksShade ground = shade_of(ground_colour);
    LooksShade inked = looks_over(ink, ground);
    if (!clear || inked_pixels(raster, &box, inked) < ink_least) {
        return UINT32_MAX;
    }
    uint32_t ratio = looks_ratio_tenths(inked, ground);
    uint32_t kind = style << 1 | (looks_large(style) ? 1u : 0u);
    if (ratio >= looks_wanted_tenths(style) || excused_525(style, ink, ground_colour)) {
        return 0;
    }
    return kind * style_share + least_of(ratio, ratio_most) + 1;
}

static uint64_t mixed(uint64_t key, uint64_t value) {
    return (key ^ value) * mix_prime;
}

static uint64_t palette_of(const JuiEngine *engine) {
    JuiHostTheme theme = jui_host_theme_state();
    uint64_t key = mixed(mix_basis, engine->scale);
    key = mixed(key, (uint64_t)theme.theme << half | (uint64_t)theme.mode << 1 | theme.high_contrast);
    for (uint32_t token = 0; token < sdk_token_count; token++) {
        key = mixed(key, jui_host_token(token));
    }
    return key;
}

static uint64_t mix_effect(uint64_t key, const JuiWayEffect *effect) {
    if (effect->kind == jui_way_effect_none) {
        return key;
    }
    key = mixed(mixed(key, effect->kind), effect->alpha);
    return mixed(mixed(mixed(key, effect->draw), effect->progress), effect->point);
}

static uint64_t key_of(const JuiFrame *frame, uint32_t index, uint64_t palette) {
    const JuiDraw *text = &frame->draws[index];
    JuiRect shown = shown_of(frame, text);
    uint64_t key = mix_effect(mixed(palette, text->style), &frame->ways.effect);
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool ground = i != index && draw->kind != jui_draw_text && pass_node(frame, draw->node);
        if (ground && (draw->kind == jui_draw_scrim || pass_meets(shown_of(frame, draw), shown))) {
            key = mixed(mixed(key, (uint64_t)draw->kind << 1 | (i < index ? 1u : 0u)), draw->style);
        }
    }
    return key;
}

static const InvariantLook *look_of(const InvariantLooks *looks, uint64_t key) {
    for (uint32_t i = 0; i < looks->look_count; i++) {
        if (looks->looks[i].key == key) {
            return &looks->looks[i];
        }
    }
    return 0;
}

static bool judged(const Pass *pass, uint32_t node, uint64_t key) {
    const InvariantLook *look = look_of(&pass->checks->looks, key);
    if (look != 0 && look->detail != 0) {
        pass_found(pass, "text_contrast", node, look->detail - 1);
    }
    return look != 0;
}

static uint64_t placed_key(const JuiFrame *frame, uint32_t index, uint64_t key) {
    JuiRect shown = shown_of(frame, &frame->draws[index]);
    return mixed(mixed(key, shown.point), shown.size);
}

static void widen(InvariantLooks *looks, JuiRect shown, uint32_t scale) {
    uint32_t top = device_of(sdk_top(shown.point), scale);
    uint32_t bottom = device_of(sdk_top(shown.point) + sdk_height(shown.size), scale) + 1;
    looks->top = top < looks->top ? top : looks->top;
    looks->bottom = bottom > looks->bottom ? bottom : looks->bottom;
}

uint32_t invariants_contrast_plan(Invariants *checks, JuiEngine *engine) {
    static Disabled disabled;
    Pass pass = {checks, engine, &engine->frame};
    const JuiFrame *frame = pass.frame;
    InvariantLooks *looks = &checks->looks;
    uint64_t palette = palette_of(engine);
    looks->planned = 0;
    looks->top = UINT32_MAX;
    looks->bottom = 0;
    find_disabled(frame, &disabled);
    for (uint32_t i = 0; i < frame->draw_count && looks->planned < invariant_plan_cap; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool text = pass_words(draw) && pass_node(frame, draw->node);
        if (!text || exempt(frame, &disabled, draw->node)) {
            continue;
        }
        uint64_t key = key_of(frame, i, palette);
        bool unseen = look_of(looks, placed_key(frame, i, key)) == 0;
        if (!judged(&pass, draw->node, key) && unseen) {
            widen(looks, shown_of(frame, draw), engine->scale > 0 ? engine->scale : jui_scale_unit);
            looks->draws[looks->planned] = i;
            looks->keys[looks->planned++] = key;
        }
    }
    return looks->planned;
}

static void remember(InvariantLooks *looks, uint64_t key, uint32_t detail) {
    if (look_of(looks, key) == 0 && looks->look_count < invariant_look_cap) {
        InvariantLook look = {key, detail};
        looks->looks[looks->look_count++] = look;
    }
}

static bool in_band(const InvariantRaster *raster, JuiRect shown) {
    uint32_t top = least_of(device_of(sdk_top(shown.point), raster->scale), raster->height);
    uint32_t bottom = least_of(device_of(sdk_top(shown.point) + sdk_height(shown.size), raster->scale), raster->height);
    return top >= raster->first && bottom <= raster->first + raster->rows;
}

static void judge_look(const Pass *pass, const InvariantRaster *raster, uint32_t index, uint64_t key) {
    uint32_t detail = judge(pass, raster, index);
    bool skipped = detail == UINT32_MAX;
    remember(&pass->checks->looks, skipped ? placed_key(pass->frame, index, key) : key, skipped ? 0 : detail);
    if (!skipped && detail != 0) {
        pass_found(pass, "text_contrast", pass->frame->draws[index].node, detail - 1);
    }
}

uint32_t invariants_contrast(Invariants *checks, JuiEngine *engine, const InvariantRaster *raster) {
    Pass pass = {checks, engine, &engine->frame};
    InvariantLooks *looks = &checks->looks;
    uint32_t left = 0;
    looks->top = UINT32_MAX;
    looks->bottom = 0;
    for (uint32_t i = 0; i < looks->planned; i++) {
        uint32_t index = looks->draws[i];
        JuiRect shown = shown_of(pass.frame, &pass.frame->draws[index]);
        if (in_band(raster, shown)) {
            judge_look(&pass, raster, index, looks->keys[i]);
            continue;
        }
        widen(looks, shown, raster->scale);
        looks->draws[left] = index;
        looks->keys[left++] = looks->keys[i];
    }
    looks->planned = left;
    return checks->found_count;
}

uint32_t invariants_contrast_missed(Invariants *checks, JuiEngine *engine) {
    Pass pass = {checks, engine, &engine->frame};
    pass_found(&pass, "contrast_unchecked", pass.frame->draws[checks->looks.draws[0]].node, checks->looks.planned);
    checks->looks.planned = 0;
    return checks->found_count;
}
