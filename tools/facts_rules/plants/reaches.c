#include <stdint.h>

const char *__asan_default_options(void);
const char *__asan_default_options(void)
{
    return "detect_leaks=0";
}

int32_t plant_kit(int32_t value);
int32_t plant_reaches(int32_t value);
int32_t plant_reaches(int32_t value)
{
    return plant_kit(value);
}
