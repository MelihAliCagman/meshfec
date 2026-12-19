#include <random>

#include "check.hpp"
#include "meshfec/rs_erasure.hpp"

int main() {
    std::mt19937 rng(42);
    auto rastgele_paket = [&](size_t n) {
        Bytes b(n);
        for (auto& x : b) x = static_cast<uint8_t>(rng());
        return b;
    };

    // Elle kontrol: k=3, m=2, parite paketleri veriye dokunmaz.
    {
        std::vector<Bytes> veri = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
        std::vector<Bytes> parite = rs_encode(veri, 2);
        CHECK(parite.size() == 2);
        CHECK(parite[0].size() == 3);

        // 2 veri paketi kayip: parite ile kurtar.
        std::vector<std::optional<Bytes>> p = {std::nullopt, veri[1], std::nullopt, parite[0], parite[1]};
        CHECK(rs_decode(p, 3) == veri);
    }

    // Tum kayip desenleri: k=4, m=3 -> 7 paketten en fazla 3 kayip, her kombinasyon.
    {
        const size_t k = 4, m = 3;
        std::vector<Bytes> veri;
        for (size_t i = 0; i < k; i++) veri.push_back(rastgele_paket(50));
        std::vector<Bytes> parite = rs_encode(veri, m);

        std::vector<Bytes> hepsi = veri;
        hepsi.insert(hepsi.end(), parite.begin(), parite.end());

        for (unsigned maske = 0; maske < (1u << (k + m)); maske++) {
            int kayip = __builtin_popcount(maske);
            std::vector<std::optional<Bytes>> p;
            for (size_t i = 0; i < k + m; i++)
                p.push_back((maske >> i) & 1 ? std::nullopt : std::optional<Bytes>(hepsi[i]));
            if (kayip <= static_cast<int>(m))
                CHECK(rs_decode(p, k) == veri);
            else
                CHECK_THROWS(rs_decode(p, k), std::invalid_argument);
        }
    }

    // Buyuk parametreler: k=20, m=10, rastgele 10 kayip.
    {
        const size_t k = 20, m = 10;
        std::vector<Bytes> veri;
        for (size_t i = 0; i < k; i++) veri.push_back(rastgele_paket(1200));
        std::vector<Bytes> parite = rs_encode(veri, m);

        std::vector<std::optional<Bytes>> p;
        for (auto& b : veri) p.push_back(b);
        for (auto& b : parite) p.push_back(b);
        for (int tekrar = 0; tekrar < 50; tekrar++) {
            auto q = p;
            size_t silinen = 0;
            while (silinen < m) {
                size_t i = rng() % q.size();
                if (q[i]) { q[i] = std::nullopt; silinen++; }
            }
            CHECK(rs_decode(q, k) == veri);
        }
    }

    // Hatali girdiler.
    CHECK_THROWS(rs_encode({}, 2), std::invalid_argument);
    CHECK_THROWS(rs_encode({{1, 2}, {3}}, 1), std::invalid_argument);
    CHECK_THROWS(rs_encode(std::vector<Bytes>(200, Bytes{1}), 100), std::invalid_argument);

    std::puts("test_rs: tamam");
}
