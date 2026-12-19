#pragma once
// Kare kodlayici ve birlestirici.
//
// Kodlama: kare = [4 bayt uzunluk (big-endian)] + kare verisi, sifirla doldurulup
// payload_boyut'luk k parcaya bolunur. rs_encode ile m parite paketi eklenir.
// Cikti: k+m adet Paket (index 0..k-1 veri, k..k+m-1 parite).
//
// Birlestirme: FrameAssembler paketleri frame_id'ye gore toplar. Bir kare icin
// k paket ulasinca kareyi geri kurar ve dondurur. Ayni kare bir daha teslim edilmez.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <vector>

#include "packet.hpp"
#include "rs_erasure.hpp"

inline std::vector<Paket> frame_encode(uint32_t frame_id, const Bytes& kare,
                                       size_t payload_boyut, size_t m) {
    if (payload_boyut == 0 || payload_boyut > PAKET_MAX_PAYLOAD)
        throw std::invalid_argument("payload_boyut gecersiz");
    if (kare.size() > 0xFFFFFFFFu - 4) throw std::invalid_argument("kare cok buyuk");

    const size_t toplam = 4 + kare.size();
    const size_t k = (toplam + payload_boyut - 1) / payload_boyut;
    if (k + m > 256) throw std::invalid_argument("k+m 256'yi asamaz");

    Bytes ham(k * payload_boyut, 0);
    for (int i = 0; i < 4; i++) ham[i] = static_cast<uint8_t>(kare.size() >> (24 - 8 * i));
    std::copy(kare.begin(), kare.end(), ham.begin() + 4);

    std::vector<Bytes> veri;
    for (size_t i = 0; i < k; i++)
        veri.emplace_back(ham.begin() + i * payload_boyut, ham.begin() + (i + 1) * payload_boyut);
    std::vector<Bytes> parite = rs_encode(veri, m);

    std::vector<Paket> paketler;
    for (size_t i = 0; i < k + m; i++) {
        Paket p;
        p.frame_id = frame_id;
        p.index = static_cast<uint8_t>(i);
        p.k = static_cast<uint8_t>(k);
        p.m = static_cast<uint8_t>(m);
        p.payload = i < k ? std::move(veri[i]) : std::move(parite[i - k]);
        paketler.push_back(std::move(p));
    }
    return paketler;
}

class FrameAssembler {
public:
    // max_kare: ayni anda bellekte tutulan en fazla kare sayisi; asilirsa en eski frame_id atilir.
    explicit FrameAssembler(size_t max_kare = 64) : max_kare_(max_kare) {}

    // Paketi ekler. Kare tamamlandiysa kareyi, aksi halde nullopt dondurur.
    std::optional<Bytes> ekle(const Paket& p) {
        if (p.k == 0 || p.index >= p.k + p.m) return std::nullopt;

        auto it = kareler_.find(p.frame_id);
        if (it == kareler_.end()) {
            if (bitenler_.count(p.frame_id)) return std::nullopt;
            kareler_.emplace(p.frame_id, Durum{p.k, p.m, p.payload.size(),
                                               std::vector<std::optional<Bytes>>(p.k + p.m), 0});
            while (kareler_.size() > max_kare_) kareler_.erase(kareler_.begin());
            it = kareler_.find(p.frame_id);
            if (it == kareler_.end()) return std::nullopt;  // en eski kareydi, atildi
        }

        Durum& d = it->second;
        if (p.k != d.k || p.m != d.m || p.payload.size() != d.boyut) return std::nullopt;
        if (d.paketler[p.index]) return std::nullopt;  // kopya
        d.paketler[p.index] = p.payload;
        if (++d.say < d.k) return std::nullopt;

        std::optional<Bytes> kare = coz(d);
        kareler_.erase(it);
        bitenler_.insert(p.frame_id);
        while (bitenler_.size() > 4 * max_kare_) bitenler_.erase(bitenler_.begin());
        return kare;
    }

    size_t bekleyen() const { return kareler_.size(); }

private:
    struct Durum {
        uint8_t k, m;
        size_t boyut;
        std::vector<std::optional<Bytes>> paketler;
        size_t say;
    };

    static std::optional<Bytes> coz(const Durum& d) {
        std::vector<Bytes> veri = rs_decode(d.paketler, d.k);
        Bytes ham;
        for (const Bytes& b : veri) ham.insert(ham.end(), b.begin(), b.end());

        size_t n = 0;
        for (int i = 0; i < 4; i++) n = (n << 8) | ham[i];
        if (n > ham.size() - 4) return std::nullopt;
        return Bytes(ham.begin() + 4, ham.begin() + 4 + n);
    }

    size_t max_kare_;
    std::map<uint32_t, Durum> kareler_;
    std::set<uint32_t> bitenler_;
};
