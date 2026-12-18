#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hashlib {

class md5 {
public:
    md5() { reset(); }

    void reset() {
        state_ = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u};
        total_ = 0;
        used_ = 0;
    }

    template <typename It>
    void update(It first, It last) {
        for (; first != last; ++first) push(static_cast<uint8_t>(*first));
    }

    std::array<uint8_t, 16> digest() const {
        md5 copy = *this;
        uint64_t bits = copy.total_ * 8u;
        copy.push(0x80u);
        while (copy.used_ != 56) copy.push(0u);
        for (int i = 0; i < 8; ++i) copy.push(static_cast<uint8_t>(bits >> (8 * i)));
        std::array<uint8_t, 16> out{};
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) out[4 * i + j] = static_cast<uint8_t>(copy.state_[i] >> (8 * j));
        return out;
    }

private:
    std::array<uint32_t, 4> state_{};
    uint8_t block_[64]{};
    uint64_t total_{0};
    size_t used_{0};

    void push(uint8_t byte) {
        block_[used_++] = byte;
        ++total_;
        if (used_ == 64) {
            transform();
            used_ = 0;
        }
    }

    static uint32_t rotl(uint32_t x, unsigned c) { return (x << c) | (x >> (32u - c)); }

    void transform() {
        static const uint32_t k[64] = {
            0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
            0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
            0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
            0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
            0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
            0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
            0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
            0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
        static const unsigned r[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                       5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                                       4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                       6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
        uint32_t w[16];
        for (int i = 0; i < 16; ++i)
            w[i] = uint32_t(block_[4 * i]) | uint32_t(block_[4 * i + 1]) << 8 | uint32_t(block_[4 * i + 2]) << 16 |
                   uint32_t(block_[4 * i + 3]) << 24;
        uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
        for (unsigned i = 0; i < 64; ++i) {
            uint32_t f;
            unsigned g;
            if (i < 16) { f = (b & c) | (~b & d); g = i; }
            else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
            else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) % 16; }
            else { f = c ^ (b | ~d); g = (7 * i) % 16; }
            uint32_t t = d;
            d = c;
            c = b;
            b = b + rotl(a + f + k[i] + w[g], r[i]);
            a = t;
        }
        state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
    }
};

}
