#include <stdint.h>

struct thing;
typedef struct thing lv_obj_t;
void lv_obj_delete(struct thing *thing);

#define __PLANT_LIMIT 5

#pragma clang diagnostic ignored "-Wunused"

struct plant_box {
    lv_obj_t *label;
};

struct __attribute__((packed)) plant_frame {
    char tag;
    int32_t value;
};

__attribute__((weak)) int32_t plant_loose(void);
__attribute__((weak)) int32_t plant_loose(void)
{
    return 1;
}

int LLVMFuzzerInitialize(int *count, char ***words);
int LLVMFuzzerInitialize(int *count, char ***words)
{
    return count == (void *)0 || words == (void *)0;
}

void plant_drop(struct thing *thing);
void plant_drop(struct thing *thing)
{
    lv_obj_delete(thing);
}

static int32_t rigor_require(int32_t value)
{
    return value;
}

static int32_t __pragma(int32_t value)
{
    return value;
}

int32_t plant_faults(int32_t value);
int32_t plant_faults(int32_t value)
{
#include <stddef.h>
    if (value > __PLANT_LIMIT) {
        goto done;
    }
    value += (int32_t)sizeof(max_align_t);
    __asm__ volatile("" ::: "memory");
done:
    return __pragma(value) + rigor_require(value) + (int32_t)(sizeof(struct plant_box) + sizeof(struct plant_frame));
}

#define PLANT_LENGTH 64
#undef PLANT_LENGTH

#line 1 "other.c"
