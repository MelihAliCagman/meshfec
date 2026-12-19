#pragma once
// Tel formati (tum alanlar big-endian):
//
//   0   4  frame_id   hangi kareye ait
//   4   1  index      kare icindeki paket sirasi (0..k-1 veri, k..k+m-1 parite)
//   5   1  k          veri paketi sayisi
//   6   1  m          parite paketi sayisi
//   7   2  uzunluk    payload bayt sayisi
//   9   N  payload
//   9+N 4  crc32      ilk 9+N bayt uzerinden
//
// Bozuk, kisa ya da tutarsiz paket parse edilirken nullopt doner.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "crc32.hpp"

using Bytes = std::vector<uint8_t>;

constexpr size_t PAKET_BASLIK = 9;
constexpr size_t PAKET_CRC = 4;
constexpr size_t PAKET_MAX_PAYLOAD = 0xFFFF;

struct Paket {
    uint32_t frame_id = 0;
    uint8_t index = 0;
    uint8_t k = 0;
    uint8_t m = 0;
    Bytes payload;

    bool operator==(const Paket& o) const {
        return frame_id == o.frame_id && index == o.index && k == o.k && m == o.m &&
               payload == o.payload;
    }
};

inline Bytes paket_serialize(const Paket& p) {
    if (p.payload.size() > PAKET_MAX_PAYLOAD) throw std::invalid_argument("payload cok buyuk");

    Bytes b;
    b.reserve(PAKET_BASLIK + p.payload.size() + PAKET_CRC);
    for (int s = 24; s >= 0; s -= 8) b.push_back(static_cast<uint8_t>(p.frame_id >> s));
    b.push_back(p.index);
    b.push_back(p.k);
    b.push_back(p.m);
    b.push_back(static_cast<uint8_t>(p.payload.size() >> 8));
    b.push_back(static_cast<uint8_t>(p.payload.size()));
    b.insert(b.end(), p.payload.begin(), p.payload.end());

    uint32_t c = crc32(b.data(), b.size());
    for (int s = 24; s >= 0; s -= 8) b.push_back(static_cast<uint8_t>(c >> s));
    return b;
}

inline std::optional<Paket> paket_parse(const Bytes& b) {
    if (b.size() < PAKET_BASLIK + PAKET_CRC) return std::nullopt;

    size_t n = (static_cast<size_t>(b[7]) << 8) | b[8];
    if (b.size() != PAKET_BASLIK + n + PAKET_CRC) return std::nullopt;

    size_t govde = PAKET_BASLIK + n;
    uint32_t gelen = 0;
    for (size_t i = 0; i < 4; i++) gelen = (gelen << 8) | b[govde + i];
    if (crc32(b.data(), govde) != gelen) return std::nullopt;

    Paket p;
    for (size_t i = 0; i < 4; i++) p.frame_id = (p.frame_id << 8) | b[i];
    p.index = b[4];
    p.k = b[5];
    p.m = b[6];
    if (p.k == 0 || p.index >= p.k + p.m) return std::nullopt;
    p.payload.assign(b.begin() + PAKET_BASLIK, b.begin() + govde);
    return p;
}
