#pragma once
// CRC-32 (IEEE 802.3, polinom 0xEDB88320 yansitilmis). Test vektoru:
// crc32("123456789") == 0xCBF43926.

#include <array>
#include <cstddef>
#include <cstdint>

struct Crc32Tablo {
    std::array<uint32_t, 256> t{};
    Crc32Tablo() {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int j = 0; j < 8; j++) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
            t[i] = c;
        }
    }
};
inline const Crc32Tablo crc32_tablo;

inline uint32_t crc32(const uint8_t* veri, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = crc32_tablo.t[(c ^ veri[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
