#include <string.h>

#include "render/shade/shade.h"

static const float log2_of_e = 1.44269504088896341f;
static const float ln2_high = 0.693145751953125f;
static const float ln2_low = 1.428606765330187e-06f;
static const float exponent_floor = -87.0f;
static const float exponent_ceiling = 88.0f;
static const float half = 0.5f;
static const int32_t exponent_bias = 127;
static const uint32_t mantissa_bits = 23;
static const float series_terms[] = {0.0013888888888888889f, 0.0083333333333333333f, 0.041666666666666667f, 0.16666666666666667f, 0.5f, 1.0f, 1.0f};
static const float erf_scale = 0.3275911f;
static const float erf_terms[] = {1.061405429f, -1.453152027f, 1.421413741f, -0.284496736f, 0.254829592f};

static const float byte_maximum = 255.0f;
static const uint8_t byte_values[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
    64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
    96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143,
    144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159,
    160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175,
    176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
    192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
    208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239,
    240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};
static const float whole_bound = 4194304.0f;
static const float rounding_shift = 12582912.0f;
static const uint32_t rounding_bits = 0x4B400000u;

static int32_t nearest_whole(float value) {
    float bounded = value < -whole_bound ? -whole_bound : (value > whole_bound ? whole_bound : value);
    float shifted = bounded + rounding_shift;
    uint32_t bits = 0;
    memcpy(&bits, &shifted, sizeof bits);
    return (int32_t)(bits - rounding_bits);
}

int32_t shade_floor(float value) {
    int32_t whole = nearest_whole(value);
    return (float)whole > value ? whole - 1 : whole;
}

int32_t shade_ceiling(float value) {
    int32_t whole = nearest_whole(value);
    return (float)whole < value ? whole + 1 : whole;
}

static float power_of_two(int32_t power) {
    uint32_t bits = (uint32_t)(power + exponent_bias) << mantissa_bits;
    float result = 0.0f;
    memcpy(&result, &bits, sizeof result);
    return result;
}

static float exponential_series(float rest) {
    float sum = series_terms[0];
    for (size_t index = 1; index < sizeof series_terms / sizeof series_terms[0]; index++) {
        sum = sum * rest + series_terms[index];
    }
    return sum;
}

float shade_exponential(float value) {
    if (value < exponent_floor) {
        return 0.0f;
    }
    float bounded = value > exponent_ceiling ? exponent_ceiling : value;
    int32_t power = nearest_whole(bounded * log2_of_e);
    float rest = bounded - (float)power * ln2_high;
    rest = rest - (float)power * ln2_low;
    return exponential_series(rest) * power_of_two(power);
}

static float error_series(float ratio) {
    float series = erf_terms[0];
    for (size_t index = 1; index < sizeof erf_terms / sizeof erf_terms[0]; index++) {
        series = series * ratio + erf_terms[index];
    }
    return series * ratio;
}

float shade_error_function(float value) {
    float magnitude = value < 0.0f ? -value : value;
    float ratio = 1.0f / (1.0f + erf_scale * magnitude);
    float result = 1.0f - error_series(ratio) * shade_exponential(-magnitude * magnitude);
    if (value > 0.0f) {
        return result;
    }
    return value < 0.0f ? -result : 0.0f;
}

float shade_coverage(float distance) {
    float value = half - distance;
    if (value < 0.0f) {
        return 0.0f;
    }
    return value > 1.0f ? 1.0f : value;
}

uint8_t shade_byte(float unit) {
    float bounded = unit < 0.0f ? 0.0f : (unit > 1.0f ? 1.0f : unit);
    return byte_values[shade_floor(bounded * byte_maximum + half)];
}
