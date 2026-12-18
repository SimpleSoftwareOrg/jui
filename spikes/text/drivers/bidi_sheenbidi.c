#include "arena.h"
#include "driver.h"
#include "sample.h"
#include <SheenBidi/SheenBidi.h>

static void *sheenbidi_allocate(SBUInteger size, void *info)
{
    (void)info;
    return jui_arena_allocate(size);
}

static void *sheenbidi_reallocate(void *pointer, SBUInteger size, void *info)
{
    (void)info;
    return jui_arena_reallocate(pointer, size);
}

static void sheenbidi_free(void *pointer, void *info)
{
    (void)info;
    jui_arena_free(pointer);
}

static const SBAllocatorProtocol sheenbidi_protocol = { sheenbidi_allocate, sheenbidi_reallocate, sheenbidi_free,
                                                        0, 0, 0 };

static int count_runs(SBParagraphRef paragraph)
{
    SBLineRef line = SBParagraphCreateLine(paragraph, 0, SBParagraphGetLength(paragraph));
    int run_count;
    if (!line) {
        return -1;
    }
    run_count = (int)SBLineGetRunCount(line);
    SBLineRelease(line);
    return run_count;
}

int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size)
{
    SBCodepointSequence sequence = { SBStringEncodingUTF8, (void *)jui_sample_text, (SBUInteger)jui_sample_length };
    SBAllocatorRef allocator;
    SBAlgorithmRef algorithm;
    SBParagraphRef paragraph;
    int run_count = -1;
    (void)font_data;
    (void)font_size;
    (void)pixel_height;
    (void)atlas_pixels;
    jui_arena_reset(arena_memory, (size_t)arena_size);
    allocator = SBAllocatorCreate(&sheenbidi_protocol, 0);
    SBAllocatorSetDefault(allocator);
    jui_arena_mark_setup();
    algorithm = SBAlgorithmCreate(&sequence);
    paragraph = SBAlgorithmCreateParagraph(algorithm, 0, (SBUInteger)jui_sample_length, SBLevelDefaultLTR);
    if (paragraph) {
        run_count = count_runs(paragraph);
        SBParagraphRelease(paragraph);
    }
    SBAlgorithmRelease(algorithm);
    SBAllocatorSetDefault(0);
    SBAllocatorRelease(allocator);
    return run_count;
}
