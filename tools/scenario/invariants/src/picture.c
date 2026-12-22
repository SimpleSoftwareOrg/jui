#include "pass.h"

uint32_t invariants_picture(Invariants *checks, JuiEngine *engine, uint64_t digest, uint64_t picture) {
    Pass pass = {checks, engine, &engine->frame};
    InvariantPictures *pictures = &checks->pictures;
    uint32_t kept = pictures->taken < invariant_picture_cap ? pictures->taken : invariant_picture_cap;
    for (uint32_t i = 0; i < kept; i++) {
        if (pictures->digests[i] == digest && pictures->drawn[i] != picture) {
            pass_found(&pass, invariant_same_picture, jui_row_none, 0);
        }
    }
    uint32_t place = pictures->taken % invariant_picture_cap;
    pictures->digests[place] = digest;
    pictures->drawn[place] = picture;
    pictures->taken++;
    return checks->found_count;
}
