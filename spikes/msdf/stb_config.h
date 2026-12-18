#ifndef JUI_MSDF_STB_CONFIG_H
#define JUI_MSDF_STB_CONFIG_H

#include <stddef.h>

void *msdf_arena_allocate(void *arena, size_t size);

#define STBTT_malloc(size, arena) msdf_arena_allocate((arena), (size))
#define STBTT_free(pointer, arena) ((void)(pointer), (void)(arena))
#define STBTT_ifloor(value) ((int)__builtin_floor(value))
#define STBTT_iceil(value) ((int)__builtin_ceil(value))
#define STBTT_sqrt(value) __builtin_sqrt(value)
#define STBTT_pow(base, power) __builtin_pow((base), (power))
#define STBTT_fmod(value, divisor) __builtin_fmod((value), (divisor))
#define STBTT_cos(value) __builtin_cos(value)
#define STBTT_acos(value) __builtin_acos(value)
#define STBTT_fabs(value) __builtin_fabs(value)
#define STBTT_assert(condition) ((void)(condition))
#define STBTT_strlen(text) __builtin_strlen(text)
#define STBTT_memcpy __builtin_memcpy
#define STBTT_memset __builtin_memset

#include "stb_truetype.h"

#endif
