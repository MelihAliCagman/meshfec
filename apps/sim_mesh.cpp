// Deney: FEC'li ucan uca iletim, cok sicramali mesh agda (AODV yonlendirme).
// Her kare k=20 veri paketi + m parite paketi olarak kaynaktan hedefe gider,
// her sicrama kayipli (BurstChannel). Olculen: tam gelen kare orani.
#include <cstdio>
#include <functional>
#include <random>

#include "meshfec/aodv.hpp"
#include "meshfec/frame_codec.hpp"

struct Senaryo {
    const char* ad;
    std::function<SimNetwork(double kayip, double patlama, unsigned seed)> kur;
    NodeId kaynak, hedef;
};

// Tek nokta: m parite ile KARE adet kareyi kaynaktan hedefe yollar, ulasan kare orani (%).
static double olc(const Senaryo& s, double kayip, double patlama, size_t m, int kare_sayisi,
                  const Bytes& kare) {
    SimNetwork ag = s.kur(kayip, patlama, 42);
    AodvAg yol(ag);
    FrameAssembler birlestirici;
    int ulasan = 0;

    yol.set_teslim([&](NodeId, NodeId, const Bytes& tel) {
        auto p = paket_parse(tel);
        if (!p) return;
        if (auto r = birlestirici.ekle(*p))
            if (*r == kare) ulasan++;
    });

    for (int i = 0; i < kare_sayisi; i++) {
        for (const Paket& p : frame_encode(i, kare, 100, m))
            yol.gonder(s.kaynak, s.hedef, paket_serialize(p));
        yol.run(500);
    }
    return 100.0 * ulasan / kare_sayisi;
}

int main() {
    const int KARE = 1000;
    std::mt19937 rng(1);
    Bytes kare(2000 - 4);  // k = 20 veri paketi
    for (auto& b : kare) b = static_cast<uint8_t>(rng());

    std::vector<Senaryo> senaryolar = {
        {"cizgi 1 sicrama", [](double l, double p, unsigned s) { return topoloji_cizgi(2, l, p, s); }, 0, 1},
        {"cizgi 3 sicrama", [](double l, double p, unsigned s) { return topoloji_cizgi(4, l, p, s); }, 0, 3},
        {"cizgi 6 sicrama", [](double l, double p, unsigned s) { return topoloji_cizgi(7, l, p, s); }, 0, 6},
        {"izgara 4x4 (6 sicrama)", [](double l, double p, unsigned s) { return topoloji_izgara(4, 4, l, p, s); }, 0, 15},
    };

    std::printf("k=20, her sicramada kayip; %d kare/nokta. Deger: tam gelen kare %%\n\n", KARE);
    for (double patlama : {1.0, 5.0})
        for (double kayip : {0.02, 0.05}) {
            std::printf("sicrama basina kayip %%%g, ortalama patlama %g paket\n", kayip * 100, patlama);
            std::printf("  %-24s %8s %8s %8s\n", "", "m=0", "m=4", "m=8");
            for (const Senaryo& s : senaryolar) {
                std::printf("  %-24s", s.ad);
                for (size_t m : {0, 4, 8})
                    std::printf(" %8.1f", olc(s, kayip, patlama, m, KARE, kare));
                std::printf("\n");
            }
            std::printf("\n");
        }
}
