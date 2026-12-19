#pragma once
// Reed-Solomon silme (erasure) kodu, GF(256) uzerinde.
// k veri paketi + m parite paketi. Toplam k+m paketten HERHANGI k tanesi
// ulasirsa tum veri geri kurulur.
//
// Kodlama matrisi: sistematik, altta Cauchy matrisi.
//   C[i][j] = 1 / (x_i + y_j),  x_i = k + i,  y_j = j
// x'ler ve y'ler birbirinden farkli oldugu icin Cauchy matrisinin her kare
// alt matrisi tersinirdir; bu yuzden herhangi k satir yeterlidir.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "gf256.hpp"

using Bytes = std::vector<uint8_t>;

namespace rs_detail {

inline uint8_t gf_inv(uint8_t a) { return gf_div(1, a); }

// Kodlama matrisinin i. satiri (0..k-1 birim matris, k..k+m-1 Cauchy).
inline Bytes satir(size_t i, size_t k) {
    Bytes s(k, 0);
    if (i < k) {
        s[i] = 1;
    } else {
        for (size_t j = 0; j < k; j++)
            s[j] = gf_inv(gf_add(static_cast<uint8_t>(i), static_cast<uint8_t>(j)));
    }
    return s;
}

// a += c * b (bayt dizisi uzerinde, GF(256))
inline void ekle_carp(Bytes& a, const Bytes& b, uint8_t c) {
    if (c == 0) return;
    for (size_t i = 0; i < a.size(); i++) a[i] ^= gf_mul(c, b[i]);
}

// k x k matrisin tersi (Gauss-Jordan). Tekilse invalid_argument.
inline std::vector<Bytes> ters(std::vector<Bytes> m) {
    const size_t n = m.size();
    std::vector<Bytes> inv(n, Bytes(n, 0));
    for (size_t i = 0; i < n; i++) inv[i][i] = 1;

    for (size_t kol = 0; kol < n; kol++) {
        size_t p = kol;
        while (p < n && m[p][kol] == 0) p++;
        if (p == n) throw std::invalid_argument("matris tekil");
        std::swap(m[p], m[kol]);
        std::swap(inv[p], inv[kol]);

        uint8_t c = gf_inv(m[kol][kol]);
        for (size_t j = 0; j < n; j++) {
            m[kol][j] = gf_mul(m[kol][j], c);
            inv[kol][j] = gf_mul(inv[kol][j], c);
        }
        for (size_t r = 0; r < n; r++) {
            if (r == kol || m[r][kol] == 0) continue;
            uint8_t f = m[r][kol];
            for (size_t j = 0; j < n; j++) {
                m[r][j] ^= gf_mul(f, m[kol][j]);
                inv[r][j] ^= gf_mul(f, inv[kol][j]);
            }
        }
    }
    return inv;
}

}  // namespace rs_detail

// m adet parite paketi uretir. Veri paketleri ayni boyutta olmali, k+m <= 256.
inline std::vector<Bytes> rs_encode(const std::vector<Bytes>& veri, size_t m) {
    const size_t k = veri.size();
    if (k == 0) throw std::invalid_argument("veri bos");
    if (m == 0) return {};
    if (k + m > 256) throw std::invalid_argument("k+m 256'yi asamaz");
    for (const Bytes& p : veri)
        if (p.size() != veri[0].size())
            throw std::invalid_argument("paket boyutlari farkli");

    std::vector<Bytes> parite(m, Bytes(veri[0].size(), 0));
    for (size_t i = 0; i < m; i++) {
        Bytes s = rs_detail::satir(k + i, k);
        for (size_t j = 0; j < k; j++) rs_detail::ekle_carp(parite[i], veri[j], s[j]);
    }
    return parite;
}

// paketler: k+m uzunlukta; kayip paket std::nullopt. Ilk k tanesi veri, kalan m parite.
// En az k paket varsa k veri paketini dondurur, yoksa invalid_argument.
inline std::vector<Bytes> rs_decode(const std::vector<std::optional<Bytes>>& paketler, size_t k) {
    if (k == 0 || paketler.size() < k) throw std::invalid_argument("gecersiz k");
    if (paketler.size() > 256) throw std::invalid_argument("k+m 256'yi asamaz");

    std::vector<size_t> secilen;
    for (size_t i = 0; i < paketler.size() && secilen.size() < k; i++)
        if (paketler[i]) secilen.push_back(i);
    if (secilen.size() < k) throw std::invalid_argument("yeterli paket yok");

    const size_t boyut = paketler[secilen[0]]->size();
    for (size_t i : secilen)
        if (paketler[i]->size() != boyut)
            throw std::invalid_argument("paket boyutlari farkli");

    std::vector<Bytes> m;
    for (size_t i : secilen) m.push_back(rs_detail::satir(i, k));
    std::vector<Bytes> inv = rs_detail::ters(m);

    std::vector<Bytes> veri(k, Bytes(boyut, 0));
    for (size_t i = 0; i < k; i++)
        for (size_t j = 0; j < k; j++)
            rs_detail::ekle_carp(veri[i], *paketler[secilen[j]], inv[i][j]);
    return veri;
}
