#pragma once
#include <cstdint>
#include <stdexcept>


inline uint8_t gf_add(uint8_t a, uint8_t b) { return a ^ b; }

inline uint8_t gf_mul_slow(uint8_t a, uint8_t b) {
    uint8_t sonuc = 0;
    while (b) {
        if (b & 1) sonuc ^= a;
        bool tasma = a & 0x80;
        a <<= 1;
        if (tasma) a ^= 0x1D;
        b >>= 1;
    }
    return sonuc;
}

struct GfTablo {
    uint8_t exp[512];
    uint8_t log[256];
    GfTablo() {
        uint8_t x = 1;
        for (int i = 0; i < 255; i++) {
            exp[i] = x;
            log[x] = i;
            x = gf_mul_slow(x, 2);
        }
        for (int i = 255; i < 512; i++) exp[i] = exp[i - 255];
    }
};
inline const GfTablo tablo;

inline uint8_t gf_mul(uint8_t a, uint8_t b) {
    if (a == 0 || b == 0) return 0;
    return tablo.exp[tablo.log[a] + tablo.log[b]];
}

inline uint8_t gf_div(uint8_t a, uint8_t b) {
    if (b == 0) throw std::invalid_argument("sifira bolme");
    if (a == 0) return 0;
    return tablo.exp[tablo.log[a] + 255 - tablo.log[b]];
}


