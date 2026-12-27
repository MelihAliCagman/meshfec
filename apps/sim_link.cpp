// Deney: FEC'siz ve FEC'li kare teslim orani, bagimsiz ve burst kayipta.
// Cikti: sim_link.csv (grafik icin: python tools/plot.py)
#include <cstdio>
#include <random>

#include "meshfec/channel.hpp"
#include "meshfec/frame_codec.hpp"

// Bir kareyi kanaldan gecirir, teslim edildiyse true.
template <class K>
bool dene(K& kanal, uint32_t id, const Bytes& kare, size_t payload, size_t m) {
    FrameAssembler asm_;
    bool teslim = false;
    for (const Paket& p : frame_encode(id, kare, payload, m))
        if (kanal.deliver())
            if (auto r = asm_.ekle(p)) teslim = (*r == kare);
    return teslim;
}

int main() {
    const int KARE = 5000;
    const size_t PAYLOAD = 100;
    std::mt19937 rng(1);
    Bytes kare(2000 - 4);  // 2000 bayt -> k = 20 veri paketi
    for (auto& b : kare) b = static_cast<uint8_t>(rng());

    FILE* f = std::fopen("sim_link.csv", "w");
    if (!f) { std::perror("sim_link.csv"); return 1; }
    std::fprintf(f, "patlama,kayip,m,teslim\n");
    std::printf("k=20, %d kare/nokta\n%7s %6s %4s %8s\n", KARE, "patlama", "kayip", "m", "teslim%");

    for (double patlama : {1.0, 5.0, 10.0})
        for (int yuzde = 1; yuzde <= 20; yuzde++)
            for (size_t m : {0, 2, 4, 8}) {
                BurstChannel kanal = BurstChannel::from_avg(yuzde / 100.0, patlama, 42);
                int ok = 0;
                for (int i = 0; i < KARE; i++) ok += dene(kanal, i, kare, PAYLOAD, m);
                double oran = 100.0 * ok / KARE;
                std::fprintf(f, "%g,%d,%zu,%.2f\n", patlama, yuzde, m, oran);
                if (yuzde % 5 == 0)
                    std::printf("%7g %5d%% %4zu %8.1f\n", patlama, yuzde, m, oran);
            }
    std::fclose(f);
}
