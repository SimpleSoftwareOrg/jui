
#include "qr.h"

enum {
    level_count = 4,
    block_cap = 8,
    byte_mode = 4,
    mode_bits = 4,
    count_bits = 8,
    gf_reduce = 285,
    gf_top = 7,
    gf_generator = 2,
    pad_first = 236,
    pad_second = 17,
    align_from = 2,
    align_step = 7,
    late_version = 7,
    version_modules = 36,
    module_slope = 16,
    module_base = 128,
    module_offset = 64,
    align_area = 25,
    align_overlap = 10,
    align_shared = 55,
    pad_period = 2
};

static const uint8_t ecc_per_block[level_count][display_qr_versions + 1] = {
    {0, 7, 10, 15, 20, 26, 18, 20, 24, 30},
    {0, 10, 16, 26, 18, 24, 16, 18, 22, 22},
    {0, 13, 22, 18, 26, 18, 24, 18, 22, 20},
    {0, 17, 28, 22, 16, 22, 28, 26, 26, 24},
};

static const uint8_t block_count[level_count][display_qr_versions + 1] = {
    {0, 1, 1, 1, 1, 1, 2, 2, 2, 2},
    {0, 1, 1, 1, 2, 2, 4, 4, 4, 5},
    {0, 1, 1, 2, 2, 4, 4, 6, 6, 8},
    {0, 1, 1, 2, 4, 4, 4, 5, 6, 8},
};

static const uint8_t byte_values[qr_byte_mask + 1] = {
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

static uint8_t stream[display_qr_codeword_cap];
static uint8_t blocks[block_cap][display_qr_ecc_cap];
static uint8_t ordered[display_qr_codeword_cap];

uint8_t qr_byte(uint32_t value) {
    return byte_values[value & qr_byte_mask];
}

static uint32_t raw_codewords(uint32_t version) {
    uint32_t modules = ((module_slope * version + module_base) * version) + module_offset;
    if (version >= align_from) {
        uint32_t aligns = version / align_step + align_from;
        modules -= (align_area * aligns - align_overlap) * aligns - align_shared;
    }
    modules -= version >= late_version ? version_modules : 0;
    return modules / qr_byte_bits;
}

uint32_t display_qr_capacity(uint32_t version, uint32_t level) {
    if (version == 0 || version > display_qr_versions || level >= level_count) {
        return 0;
    }
    return raw_codewords(version) - (uint32_t)ecc_per_block[level][version] * block_count[level][version];
}

static uint32_t gf_multiply(uint32_t first, uint32_t second) {
    uint32_t product = 0;
    for (uint32_t i = 0; i <= gf_top; i++) {
        product = (product << 1) ^ ((product >> gf_top) * gf_reduce);
        product ^= ((second >> (gf_top - i)) & 1) * first;
    }
    return product;
}

static void divisor(uint32_t degree, uint8_t *result) {
    uint32_t root = 1;
    for (uint32_t i = 0; i < degree; i++) {
        result[i] = 0;
    }
    result[degree - 1] = 1;
    for (uint32_t i = 0; i < degree; i++) {
        for (uint32_t j = 0; j < degree; j++) {
            uint32_t next = j + 1 < degree ? result[j + 1] : 0;
            result[j] = qr_byte(gf_multiply(result[j], root) ^ next);
        }
        root = gf_multiply(root, gf_generator);
    }
}

void display_qr_reed_solomon(const uint8_t *data, uint32_t length, uint32_t degree, uint8_t *ecc) {
    uint8_t generator[display_qr_ecc_cap];
    divisor(degree, generator);
    for (uint32_t i = 0; i < degree; i++) {
        ecc[i] = 0;
    }
    for (uint32_t i = 0; i < length; i++) {
        uint32_t factor = data[i] ^ ecc[0];
        for (uint32_t j = 0; j < degree; j++) {
            uint32_t next = j + 1 < degree ? ecc[j + 1] : 0;
            ecc[j] = qr_byte(next ^ gf_multiply(generator[j], factor));
        }
    }
}

static void put_bits(uint32_t *position, uint32_t value, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        uint32_t bit = (value >> (count - 1 - i)) & 1;
        uint32_t index = *position / qr_byte_bits;
        stream[index] = qr_byte(stream[index] | bit << (gf_top - *position % qr_byte_bits));
        *position += 1;
    }
}

static void fill_stream(const uint8_t *text, uint32_t length, uint32_t capacity) {
    uint32_t position = 0;
    for (uint32_t i = 0; i < capacity; i++) {
        stream[i] = 0;
    }
    put_bits(&position, byte_mode, mode_bits);
    put_bits(&position, length, count_bits);
    for (uint32_t i = 0; i < length; i++) {
        put_bits(&position, text[i], qr_byte_bits);
    }
    uint32_t used = (position + mode_bits + gf_top) / qr_byte_bits;
    for (uint32_t i = used; i < capacity; i++) {
        stream[i] = (i - used) % pad_period == 0 ? pad_first : pad_second;
    }
}

static uint32_t interleave_data(uint32_t version, uint32_t level) {
    uint32_t count = block_count[level][version];
    uint32_t raw = raw_codewords(version);
    uint32_t short_count = count - raw % count;
    uint32_t short_data = raw / count - ecc_per_block[level][version];
    uint32_t used = 0;
    for (uint32_t column = 0; column <= short_data; column++) {
        for (uint32_t block = 0, start = 0; block < count; block++) {
            uint32_t length = short_data + (block >= short_count ? 1 : 0);
            ordered[used] = stream[start + column];
            used += column < length ? 1 : 0;
            start += length;
        }
    }
    return used;
}

static uint32_t interleave(uint32_t version, uint32_t level) {
    uint32_t count = block_count[level][version];
    uint32_t used = interleave_data(version, level);
    for (uint32_t column = 0; column < ecc_per_block[level][version]; column++) {
        for (uint32_t block = 0; block < count; block++) {
            ordered[used] = blocks[block][column];
            used++;
        }
    }
    return used;
}

uint32_t qr_build(const uint8_t *text, uint32_t length, uint32_t version, uint32_t level) {
    uint32_t count = block_count[level][version];
    uint32_t degree = ecc_per_block[level][version];
    uint32_t short_count = count - raw_codewords(version) % count;
    uint32_t short_data = raw_codewords(version) / count - degree;
    fill_stream(text, length, display_qr_capacity(version, level));
    for (uint32_t block = 0, start = 0; block < count; block++) {
        uint32_t size = short_data + (block >= short_count ? 1 : 0);
        display_qr_reed_solomon(stream + start, size, degree, blocks[block]);
        start += size;
    }
    return interleave(version, level);
}

const uint8_t *qr_codewords(void) {
    return ordered;
}
