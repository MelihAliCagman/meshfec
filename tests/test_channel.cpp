#include "check.hpp"
#include "meshfec/channel.hpp"

// n paket gonderip kayip oranini ve ortalama kayip-patlama uzunlugunu olcer.
template <class K>
void olc(K& kanal, int n, double& oran, double& patlama) {
    long kayip = 0, patlamalar = 0, uzunluk = 0;
    bool onceki = false;
    for (int i = 0; i < n; i++) {
        bool dustu = !kanal.deliver();
        if (dustu) {
            kayip++;
            uzunluk++;
            if (!onceki) patlamalar++;
        }
        onceki = dustu;
    }
    oran = double(kayip) / n;
    patlama = patlamalar ? double(uzunluk) / patlamalar : 0;
}

int main() {
    const int N = 1000000;
    double oran, patlama;

    // Bagimsiz kanal: oran tutmali, patlama ~ 1/(1-p).
    LossChannel duz(0.1, 1);
    olc(duz, N, oran, patlama);
    CHECK(oran > 0.095 && oran < 0.105);

    // Burst kanal: hedef oran ve patlama uzunlugu tutmali.
    for (double hedef : {0.02, 0.10, 0.20})
        for (double uzun : {1.0, 5.0, 10.0}) {
            BurstChannel k = BurstChannel::from_avg(hedef, uzun, 7);
            olc(k, N, oran, patlama);
            CHECK(oran > hedef * 0.9 && oran < hedef * 1.1);
            CHECK(patlama > uzun * 0.9 && patlama < uzun * 1.1);
        }

    // Ayni seed ayni dizi.
    BurstChannel a = BurstChannel::from_avg(0.1, 5, 99), b = BurstChannel::from_avg(0.1, 5, 99);
    for (int i = 0; i < 1000; i++) CHECK(a.deliver() == b.deliver());

    // Kayipsiz kanal hic dusurmez.
    BurstChannel temiz = BurstChannel::from_avg(0.0, 5, 3);
    for (int i = 0; i < 10000; i++) CHECK(temiz.deliver());

    // Gecersiz parametreler.
    CHECK_THROWS(BurstChannel::from_avg(1.0, 5, 1), std::invalid_argument);
    CHECK_THROWS(BurstChannel::from_avg(0.1, 0.5, 1), std::invalid_argument);
    CHECK_THROWS(BurstChannel(0.1, 0.0, 1), std::invalid_argument);
    CHECK_THROWS(BurstChannel::from_avg(0.8, 1, 1), std::invalid_argument);  // p_gb > 1

    std::puts("test_channel: tamam");
}
