#include <string.h>

#include "internal.h"

enum { length_bit = 8 };

static const uint32_t words_basis = 2166136261u;
static const uint32_t words_prime = 16777619u;

static uint32_t hash_of(struct text_atlas_words words) {
    uint32_t hash = words_basis;
    for (uint32_t index = 0; index < words.length; index++) {
        hash = (hash ^ words.bytes[index]) * words_prime;
    }
    return hash;
}

static uint32_t place_of(const struct text_atlas *atlas, uint32_t words) {
    uint32_t oldest = 0;
    for (uint32_t index = 0; index < text_atlas_sign_capacity; index++) {
        if (atlas->signs[index].words == words) {
            return index;
        }
        oldest = atlas->signs[index].used < atlas->signs[oldest].used ? index : oldest;
    }
    return oldest;
}

static struct render_area texels_of(const struct text_atlas *atlas, uint32_t place) {
    int32_t column = (int32_t)(place % text_atlas_sign_columns);
    int32_t row = (int32_t)(place / text_atlas_sign_columns);
    return (struct render_area){column * text_atlas_sign_pitch, atlas->side + row * text_atlas_sign_pitch, text_atlas_sign_texels, text_atlas_sign_texels};
}

static enum text_atlas_sign_state add_sign(struct text_atlas *atlas, struct text_atlas_words words, uint32_t place) {
    uint32_t start = atlas->new_sign_bytes;
    if (words.length + text_atlas_new_sign_head > text_atlas_new_sign_capacity - start) {
        atlas->sign_wanted = atlas->sign_wanted || start > 0;
        return start > 0 ? text_atlas_sign_waiting : text_atlas_sign_none;
    }
    uint32_t head = place | words.length << length_bit;
    memcpy(atlas->new_signs + start, &head, sizeof head);
    memcpy(atlas->new_signs + start + text_atlas_new_sign_head, words.bytes, words.length);
    atlas->new_sign_bytes = start + text_atlas_new_sign_head + words.length;
    return text_atlas_sign_ready;
}

static enum text_atlas_sign_state find_place(struct text_atlas *atlas, struct text_atlas_words words, uint32_t *place) {
    uint32_t hash = hash_of(words);
    *place = place_of(atlas, hash);
    struct text_atlas_sign *sign = &atlas->signs[*place];
    uint32_t now = atlas->frame + 1;
    enum text_atlas_sign_state state = text_atlas_sign_ready;
    if (sign->words != hash) {
        state = sign->used == now ? text_atlas_sign_none : add_sign(atlas, words, *place);
    }
    if (state == text_atlas_sign_ready) {
        *sign = (struct text_atlas_sign){hash, now};
    }
    return state;
}

void atlas_forget_signs(struct text_atlas *atlas) {
    memset(atlas->signs, 0, sizeof atlas->signs);
    atlas->new_sign_bytes = 0;
}

int32_t text_atlas_height(const struct text_atlas *atlas) {
    return atlas->sign_rows ? atlas->side + text_atlas_sign_pitch * text_atlas_sign_columns : atlas->side;
}

enum text_atlas_sign_state text_atlas_sign(struct text_atlas *atlas, struct text_atlas_words words, struct render_area *texels) {
    if (atlas == NULL || !atlas->sign_source) {
        return text_atlas_sign_none;
    }
    if (!atlas->sign_rows) {
        atlas->sign_wanted = true;
        return text_atlas_sign_waiting;
    }
    uint32_t place = 0;
    enum text_atlas_sign_state state = find_place(atlas, words, &place);
    *texels = texels_of(atlas, place);
    return state;
}
